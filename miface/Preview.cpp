// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "ManetMiFace"
#include <android/hidl/token/1.0/ITokenManager.h>
#include <dlfcn.h>
#include <hwbinder/ProcessState.h>

#include <cstring>
#include <memory>
#include <mutex>

#include "OverlayProducer.h"

// The isolated stock camera NDK accepts native handles, not platform windows.
struct ACaptureSessionOutput;
struct ACameraOutputTarget;
extern "C" int ACaptureSessionOutput_create(const native_handle_t*, ACaptureSessionOutput**);
extern "C" int ACameraOutputTarget_create(const native_handle_t*, ACameraOutputTarget**);
extern "C" void ACaptureSessionOutput_free(ACaptureSessionOutput*);

namespace {
using android::hardware::hidl_vec;
using android::hidl::token::V1_0::ITokenManager;
using manet::IGraphicBufferProducer;
constexpr int kCameraError = -10000;  // ACAMERA_ERROR_UNKNOWN
constexpr int kConsumerUsageBits = 10;  // HIDL query for NATIVE_WINDOW_CONSUMER_USAGE_BITS

// Offsets of the instructions after BL in the hash-pinned libmiface.so.
// The analysis calls always keep the original handle, even during enrollment.
uintptr_t returnOffset(void* pc) {
    Dl_info info{};
    if (!dladdr(pc, &info) || !info.dli_fbase) return 0;
    return reinterpret_cast<uintptr_t>(pc) - reinterpret_cast<uintptr_t>(info.dli_fbase);
}

struct Preview {
    android::sp<ITokenManager> manager;
    hidl_vec<uint8_t> token;
    native_handle_t* handle = nullptr;
    const native_handle_t* source = nullptr;
    ACaptureSessionOutput* output = nullptr;

    bool init(const native_handle_t* h) {
        if (!h || h->version != sizeof(native_handle_t) || h->numFds != 0 || h->numInts < 2 ||
            h->numInts > 65)
            return false;
        const int size = h->data[0];
        if (size < 1 || size > (h->numInts - 1) * 4) return false;
        hidl_vec<uint8_t> input;
        input.resize(size);
        memcpy(input.data(), h->data + 1, size);
        // mifaced runs an AIDL pool. The HIDL producer also needs workers
        // for concurrent dequeue, release and disconnect requests.
        static const bool ready = [] {
            auto state = android::hardware::ProcessState::self();
            if (state->getMaxThreads() < 4 && state->setThreadPoolConfiguration(4, false))
                return false;
            state->startThreadPool();
            return true;
        }();
        if (!ready) return false;
        manager = ITokenManager::getService();
        if (!manager) return false;
        auto base = manager->get(input).withDefault(nullptr);
        if (!base) return false;
        auto target = IGraphicBufferProducer::castFrom(base).withDefault(nullptr);
        if (!target || !target->isRemote()) return false;
        int usage = -1;
        auto result = target->query(kConsumerUsageBits, [&](int s, int u) {
            if (!s) usage = u;
        });
        if (!result.isOk() || usage != 0x900) {
            ALOGE("Unexpected preview consumer usage %#x", usage);
            return false;
        }
        auto proxy = android::sp<manet::OverlayProducer>::make(target);
        if (!manager->createToken(proxy, [&](const auto& t) { token = t; }).isOk() ||
            token.size() == 0 || token.size() > 256)
            return false;
        const int words = (token.size() + 3) / 4;
        handle = native_handle_create(0, words + 1);
        if (!handle) return false;
        handle->data[0] = token.size();
        memset(handle->data + 1, 0, words * 4);
        memcpy(handle->data + 1, token.data(), token.size());
        source = h;
        return true;
    }

    ~Preview() {
        if (token.size() && !manager->unregister(token).withDefault(false))
            ALOGW("Failed to release preview token");
        if (handle) native_handle_delete(handle);
    }
};

// There is one front camera. Do not hold this lock across Binder or NDK calls.
std::mutex lock;
std::shared_ptr<Preview> active;
}  // namespace

extern "C" int MCaptureSessionOutput_create(const native_handle_t* h, ACaptureSessionOutput** out) {
    uintptr_t pc = returnOffset(__builtin_return_address(0));
    if (pc == 0x177fc) return ACaptureSessionOutput_create(h, out);
    if (pc != 0x178f8 || !out) return kCameraError;
    auto preview = std::make_shared<Preview>();
    if (!preview->init(h)) {
        ALOGE("Could not register protected preview");
        return kCameraError;
    }
    int rc = ACaptureSessionOutput_create(preview->handle, &preview->output);
    if (rc) return rc;
    {
        std::lock_guard guard(lock);
        if (!active) {
            active = preview;
            *out = preview->output;
            ALOGI("Registered protected enrollment preview");
            return 0;
        }
    }
    ACaptureSessionOutput_free(preview->output);
    ALOGE("Previous preview still active");
    return kCameraError;
}

extern "C" int MCameraOutputTarget_create(const native_handle_t* h, ACameraOutputTarget** out) {
    uintptr_t pc = returnOffset(__builtin_return_address(0));
    if (pc == 0x17888) return ACameraOutputTarget_create(h, out);
    if (pc != 0x17964) return kCameraError;
    std::shared_ptr<Preview> preview;
    {
        std::lock_guard guard(lock);
        preview = active;
    }
    if (!preview || preview->source != h) return kCameraError;
    return ACameraOutputTarget_create(preview->handle, out);
}

extern "C" void MCaptureSessionOutput_free(ACaptureSessionOutput* output) {
    // Stock close_camera frees the preview target before the output.
    std::shared_ptr<Preview> released;
    {
        std::lock_guard guard(lock);
        if (active && active->output == output) released = std::move(active);
    }
    ACaptureSessionOutput_free(output);
    if (released) ALOGI("Closed enrollment preview");
}
