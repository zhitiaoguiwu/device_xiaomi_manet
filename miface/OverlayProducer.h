// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <android/hardware/graphics/bufferqueue/1.0/IGraphicBufferProducer.h>
#include <android/hardware_buffer.h>
#include <log/log.h>
#include <sys/stat.h>
#include <vndk/hardware_buffer.h>

#include <atomic>
#include <cerrno>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace manet {
using namespace android::hardware::graphics::bufferqueue::V1_0;
using android::sp;
using android::hardware::hidl_handle;
using android::hardware::Return;
using android::hardware::Void;
using android::hardware::graphics::common::V1_0::PixelFormat;
using android::hardware::media::V1_0::AnwBuffer;

// BLAST adds GPU_TEXTURE to normal dequeues. Attach our own protected preview
// allocation so LayerFE blacks it out instead of importing it for GPU
// composition.
class OverlayProducer final : public IGraphicBufferProducer {
    static constexpr uint32_t kTexture = AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE;
    static constexpr uint32_t kOverlay = AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY;
    static constexpr uint32_t kUbwc = 0x10000000;
    static constexpr uint32_t kPreview =
            uint32_t(AHARDWAREBUFFER_USAGE_CAMERA_WRITE) | AHARDWAREBUFFER_USAGE_PROTECTED_CONTENT | kOverlay;
    static constexpr int kReallocate = 1;  // BufferQueueDefs::BUFFER_NEEDS_REALLOCATION
    static constexpr size_t kMaxBuffers = 32;

    const sp<IGraphicBufferProducer> output;
    std::atomic<uint32_t> generation{0};
    std::atomic<bool> allow{true};
    std::atomic<bool> logged{false};

    // Only issue handles allocated by this proxy. Never pass a returned
    // consumer handle directly to the camera, even if its ID matches.
    using Buffer = std::shared_ptr<AnwBuffer>;
    std::mutex mutex;
    std::unordered_map<uint64_t, Buffer> pool;
    std::unordered_map<int, Buffer> slots;

    static bool sameStorage(const native_handle_t* a, const native_handle_t* b) {
        if (!a || !b || !a->numFds || a->numFds != b->numFds) return false;
        for (int i = 0; i < a->numFds; ++i) {
            struct stat x{}, y{};
            if (fstat(a->data[i], &x) || fstat(b->data[i], &y) || x.st_dev != y.st_dev ||
                x.st_ino != y.st_ino)
                return false;
        }
        return true;
    }

    bool finishSlot(int32_t slot) {
        std::lock_guard guard(mutex);
        return slots.erase(slot) == 1;
    }

    int allocate(PixelFormat fmt, uint32_t usage, Buffer& b) {
        if (!allow) return -EAGAIN;
        AHardwareBuffer_Desc d{};
        d.width = 640;
        d.height = 480;
        d.format = uint32_t(fmt);
        d.layers = 1;
        d.usage = usage;
        AHardwareBuffer* hw = nullptr;
        int rc = AHardwareBuffer_allocate(&d, &hw);
        if (rc) return rc;
        AHardwareBuffer_describe(hw, &d);
        uint64_t id = 0;
        rc = AHardwareBuffer_getId(hw, &id);
        auto nh = native_handle_clone(AHardwareBuffer_getNativeHandle(hw));
        AHardwareBuffer_release(hw);
        if (!nh) return -ENOMEM;
        b = std::make_shared<AnwBuffer>();
        b->nativeHandle.setTo(nh, true);
        if (rc || d.usage != usage || d.format != uint32_t(fmt) || d.width != 640 ||
            d.height != 480 || d.layers != 1)
            return -EINVAL;
        b->attr = {d.width, d.height, d.stride, fmt, usage, generation.load(), d.layers, id};
        return 0;
    }

    int acquire(PixelFormat fmt, uint32_t usage, Buffer& b, hidl_handle& fence) {
        bool canReuse;
        {
            std::lock_guard guard(mutex);
            canReuse = !pool.empty();
        }
        if (canReuse) {
            int rc = -EIO;
            auto ret = output->detachNextBuffer(
                    [&](int s, const AnwBuffer& released, const hidl_handle& f) {
                        rc = s;
                        if (s) return;
                        std::lock_guard guard(mutex);
                        auto it = pool.find(released.attr.id);
                        if (it == pool.end() ||
                            !sameStorage(it->second->nativeHandle, released.nativeHandle)) {
                            rc = -EINVAL;
                            return;
                        }
                        b = it->second;
                        pool.erase(it);
                        fence = f;
                    });
            if (!ret.isOk()) return -EPIPE;
            if (!rc) {
                const auto& a = b->attr;
                if (a.format == fmt && a.usage == usage && a.generationNumber == generation)
                    return 0;
                // A changed stream must get a fresh allocation and no old release
                // fence.
                fence = hidl_handle{};
            } else if (rc != -ENOMEM) {
                return rc;
            }
        }
        return allocate(fmt, usage, b);
    }

  public:
    explicit OverlayProducer(sp<IGraphicBufferProducer> target) : output(std::move(target)) {}

    Return<void> dequeueBuffer(uint32_t w, uint32_t h, PixelFormat fmt, uint32_t usage, bool timing,
                               dequeueBuffer_cb cb) override {
        auto fail = [&](int rc) {
            ALOGE("Preview dequeue %ux%u fmt=%#x usage=%#x timing=%d rc=%d", w, h, uint32_t(fmt),
                  usage, timing, rc);
            cb(rc, -1, {}, {});
            return Void();
        };
        const uint32_t flags = (usage | kOverlay) & ~kTexture;
        // The provider can return IMPLEMENTATION_DEFINED or its NV12 UBWC override.
        if (w != 640 || h != 480 || (uint32_t(fmt) != 34 && uint32_t(fmt) != 0x7fa30c06) ||
            timing || (flags & ~kUbwc) != kPreview)
            return fail(-EINVAL);
        Buffer b;
        hidl_handle fence;
        int rc = acquire(fmt, flags, b, fence);
        if (rc) return fail(rc);
        bool reserved;
        {
            std::lock_guard guard(mutex);
            reserved = pool.size() < kMaxBuffers && pool.emplace(b->attr.id, b).second;
        }
        if (!reserved) return fail(-ENOSPC);
        int slot = -1;
        auto attached = output->attachBuffer(*b, [&](int s, int n) {
            rc = s;
            slot = n;
        });
        if (!attached.isOk()) rc = -EPIPE;
        // The stock 1.0 client uses the traditional 64-slot BufferQueue.
        if (rc >= 0 && (slot < 0 || slot >= 64)) rc = -EINVAL;
        {
            std::lock_guard guard(mutex);
            if (rc >= 0 && !slots.emplace(slot, b).second) rc = -EINVAL;
            if (rc < 0) pool.erase(b->attr.id);
        }
        if (rc < 0) return fail(rc);
        if (!logged.exchange(true))
            ALOGI("First protected preview slot fmt=%#x usage=%#x -> %#x", uint32_t(fmt), usage,
                  flags);
        cb(rc | kReallocate, slot, fence, {});
        return Void();
    }

    Return<void> requestBuffer(int32_t slot, requestBuffer_cb cb) override {
        Buffer b;
        {
            std::lock_guard guard(mutex);
            auto it = slots.find(slot);
            if (it != slots.end()) b = it->second;
        }
        if (b)
            cb(0, *b);
        else
            cb(-EINVAL, {});
        return Void();
    }

    // No direct allocations or foreign buffers on this stream.
    Return<void> allocateBuffers(uint32_t, uint32_t, PixelFormat, uint32_t) override {
        return Void();
    }
    Return<int32_t> allowAllocation(bool enabled) override {
        allow = enabled;
        return 0;
    }
    Return<void> attachBuffer(const AnwBuffer&, attachBuffer_cb cb) override {
        cb(-ENOTSUP, -1);
        return Void();
    }
    Return<int32_t> detachBuffer(int32_t) override { return -ENOTSUP; }
    Return<void> detachNextBuffer(detachNextBuffer_cb cb) override {
        cb(-ENOTSUP, {}, {});
        return Void();
    }
    Return<void> getLastQueuedBuffer(getLastQueuedBuffer_cb cb) override {
        cb(-ENOTSUP, {}, {}, {});
        return Void();
    }
    Return<int32_t> setGenerationNumber(uint32_t g) override {
        int rc = output->setGenerationNumber(g).withDefault(-EPIPE);
        if (!rc) generation = g;
        return rc;
    }
    Return<int32_t> setMaxDequeuedBufferCount(int32_t count) override {
        return output->setMaxDequeuedBufferCount(count).withDefault(-EPIPE);
    }
    Return<int32_t> setAsyncMode(bool async) override {
        return output->setAsyncMode(async).withDefault(-EPIPE);
    }
    // BnHwGraphicBufferProducer requires exactly one callback, even if the
    // target died. Convert transport failures to status errors for cameraserver.
    Return<void> queueBuffer(int32_t slot, const QueueBufferInput& input,
                             queueBuffer_cb cb) override {
        if (!finishSlot(slot)) {
            cb(-EINVAL, {});
        } else if (!output->queueBuffer(slot, input, cb).isOk()) {
            cb(-EPIPE, {});
        }
        return Void();
    }
    Return<int32_t> cancelBuffer(int32_t slot, const hidl_handle& fence) override {
        if (!finishSlot(slot)) return -EINVAL;
        return output->cancelBuffer(slot, fence).withDefault(-EPIPE);
    }
    Return<void> query(int32_t what, query_cb cb) override {
        if (!output->query(what, cb).isOk()) cb(-EPIPE, 0);
        return Void();
    }
    Return<void> connect(const sp<IProducerListener>& listener, int32_t api, bool byApp,
                         connect_cb cb) override {
        if (!output->connect(listener, api, byApp, cb).isOk()) cb(-EPIPE, {});
        return Void();
    }
    Return<int32_t> disconnect(int32_t api, DisconnectMode mode) override {
        return output->disconnect(api, mode).withDefault(-EPIPE);
    }
    Return<int32_t> setSidebandStream(const hidl_handle&) override { return -ENOTSUP; }
    Return<void> getConsumerName(getConsumerName_cb cb) override {
        if (!output->getConsumerName(cb).isOk()) cb("");
        return Void();
    }
    Return<int32_t> setSharedBufferMode(bool shared) override {
        return output->setSharedBufferMode(shared).withDefault(-EPIPE);
    }
    Return<int32_t> setAutoRefresh(bool refresh) override {
        return output->setAutoRefresh(refresh).withDefault(-EPIPE);
    }
    Return<int32_t> setDequeueTimeout(int64_t timeoutNs) override {
        return output->setDequeueTimeout(timeoutNs).withDefault(-EPIPE);
    }
    Return<void> getFrameTimestamps(getFrameTimestamps_cb cb) override {
        if (!output->getFrameTimestamps(cb).isOk()) cb({});
        return Void();
    }
    Return<void> getUniqueId(getUniqueId_cb cb) override {
        if (!output->getUniqueId(cb).isOk()) cb(-EPIPE, 0);
        return Void();
    }
};
}  // namespace manet
