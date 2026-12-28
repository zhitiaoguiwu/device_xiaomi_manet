#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
#
# SPDX-FileCopyrightText: 2024 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

from hashlib import sha256
from pathlib import Path

import extract_utils.tools
from extract_utils.fixups_blob import (
    blob_fixup,
    blob_fixups_user_type,
)
from extract_utils.fixups_lib import (
    lib_fixup_remove,
    lib_fixups,
    lib_fixups_user_type,
)
from extract_utils.main import (
    ExtractUtils,
    ExtractUtilsModule,
)

namespace_imports = [
    'device/xiaomi/manet',
    'device/xiaomi/sm8650-common',
    'hardware/qcom-caf/sm8650',
    'hardware/xiaomi',
    'vendor/qcom/opensource/commonsys-intf/display',
    'vendor/xiaomi/sm8650-common',
]

def lib_fixup_vendor_suffix(lib: str, partition: str, *args, **kwargs):
    return f'{lib}-{partition}' if partition == 'vendor' else None

lib_fixups: lib_fixups_user_type = {
    (
        'android.hardware.graphics.composer3-V1-ndk',
        'android.hardware.graphics.allocator-V1-ndk',
    ): lib_fixup_remove,
}

def fixup_miface_preview(ctx, file, file_path, *args, **kwargs):
    # OS3/OS4 share this ELF. Only rename undefined imports in .dynstr.
    # Keep .text intact, including the analysis and preview call sites
    # distinguished by the shim. Both hashes include the private NDK rename.
    with open(file_path, 'r+b') as f:
        data = bytearray(f.read())
        digest = sha256(data).hexdigest()
        if digest == '6900ba6ec221080a2d5c8a63d331e8aebdeb222af32a73a7b3a7f963198c832d':
            return
        if digest != 'e876bf026f78e2a226da5a279a545f1e8d4d8367163b99febcad4b66bcc9351b':
            raise ValueError(f'Unexpected {file.basename} for manet preview shim')
        for offset, name in (
            (0x492e, b'ACaptureSessionOutput_create'),
            (0x496e, b'ACameraOutputTarget_create'),
            (0x4bfe, b'ACaptureSessionOutput_free'),
        ):
            if not data.startswith(name + b'\0', offset):
                raise ValueError(f'Unexpected MiFace import at {offset:#x}')
            data[offset] = ord('M')
        f.seek(0)
        f.write(data)


blob_fixups: blob_fixups_user_type = {
    # MiFace passes native_handle_t outputs. Keep both consumers on the
    # stock camera NDK ABI instead of mixing it with ANativeWindow outputs.
    'odm/bin/hw/mifaced': blob_fixup()
        .replace_needed('libcamera2ndk_vendor.so', 'libcamera2ndk_miface.so'),
    'odm/lib64/libmiface.so': blob_fixup()
        .replace_needed('libcamera2ndk_vendor.so', 'libcamera2ndk_miface.so')
        .call(fixup_miface_preview, need_tmp_dir=False)
        .patchelf_version('0_18')
        .add_needed('libmiface_preview.so'),
    (
        'odm/etc/camera/enhance_motiontuning.xml',
        'odm/etc/camera/night_motiontuning.xml',
        'odm/etc/camera/motiontuning.xml'
    ): blob_fixup()
        .regex_replace('xml=version', 'xml version'),
    (
        'odm/lib64/libcamxcommonutils.so',
        'vendor/lib64/libcameraopt.so',
        'odm/lib64/hw/camera.qcom.so'
    ): blob_fixup()
        .add_needed('libprocessgroup_shim.so'),
    'odm/lib64/hw/camera.xiaomi.so': blob_fixup()
        .replace_needed('libui.so', 'libui-v34.so'),
}

module = ExtractUtilsModule(
    'manet',
    'xiaomi',
    blob_fixups=blob_fixups,
    lib_fixups=lib_fixups,
    namespace_imports=namespace_imports,
    check_elf=True,
    add_firmware_proprietary_file=True,
)

def blob_fixup_c2_store(ctx, file, file_path, *args, **kwargs):
    # From manet lineage-24.0 c393c7a (zhitiaoguiwu): LOS 24 HIDL
    # ComponentStore (1.0 and 1.2) is 0x120 bytes. Check both BL
    # instructions (operator new and the constructor) before changing the
    # size passed to operator new in each Manet service.
    alloc, distance, ctor = {
        'vendor.dolby.media.c2@1.0-service': ('53020094', 0x1c, '59020094'),
        'vendor.qti.media.c2@1.0-service': ('03020094', 0x40, 'fa010094'),
        'vendor.qti.media.c2audio@1.0-service': ('54040094', 0x40, '4b040094'),
    }[file.basename]
    old = bytes.fromhex('00218052' + alloc)  # mov w0, #0x108
    new = bytes.fromhex('00248052' + alloc)  # mov w0, #0x120
    with open(file_path, 'r+b') as f:
        data = f.read()
        offset = max(data.find(old), data.find(new))
        if (data.count(old) + data.count(new) != 1 or offset % 4 or
                not data.startswith(bytes.fromhex(ctor), offset + distance)):
            raise ValueError(f'Unexpected ComponentStore allocation in {file.basename}')
        if data.startswith(old, offset):
            f.seek(offset)
            f.write(new[:4])

c2_store_fixups = {
    service: blob_fixup().call(blob_fixup_c2_store, need_tmp_dir=False)
    for service in (
        'vendor/bin/hw/vendor.dolby.media.c2@1.0-service',
        'vendor/bin/hw/vendor.qti.media.c2@1.0-service',
        'vendor/bin/hw/vendor.qti.media.c2audio@1.0-service',
    )
}

if __name__ == '__main__':
    common_module = ExtractUtils.get_module('sm8650-common', 'xiaomi')
    # Keep the composer and its private SDM ABI together.
    if Path(__file__).with_name('stock-hwc').is_file():
        # The stock composer provides the MiHwcExtension declared in ODM.
        common_module.add_proprietary_file('proprietary-files-hwc.txt')
        common_module.blob_fixups['vendor/lib64/libdisplaydebug.so'] = blob_fixup().replace_needed(
            'android.hardware.graphics.composer3-V2-ndk.so',
            'android.hardware.graphics.composer3-V3-ndk.so',
        )
    for service, size_fixup in c2_store_fixups.items():
        fixup = blob_fixup()
        fixup.merge(common_module.blob_fixups[service])
        fixup.merge(size_fixup)
        common_module.blob_fixups[service] = fixup
    utils = ExtractUtils(module, [common_module])
    utils.run()
