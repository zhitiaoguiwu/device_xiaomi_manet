#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
#
# SPDX-FileCopyrightText: 2024 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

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

def fix_camx_pipeline_destroy(ctx, file, file_path, *args, **kwargs):
    # OS4.0.2.0: Scudo aborts in DestroyPipelineDescriptor+432 on reconfigure.
    # As on OS3, skip the duplicate delete and retain the following pointer clear.
    build_id = bytes.fromhex('e4eaf5a2dda3e5e38b0c3f002030e8fb')
    prefix = bytes.fromhex('a00240f9 60ffffb4')
    suffix = bytes.fromhex('6b1240b9 bf0200f9 f7ffff17')
    delete = bytes.fromhex('405d3094')
    nop = bytes.fromhex('1f2003d5')
    with open(file_path, 'r+b') as f:
        data = f.read()
        old = prefix + delete + suffix
        new = prefix + nop + suffix
        if build_id not in data or data.count(old) + data.count(new) != 1:
            raise ValueError(f'Unexpected CamX pipeline teardown in {file.basename}')
        if old in data:
            f.seek(data.index(old) + len(prefix))
            f.write(nop)


blob_fixups: blob_fixups_user_type = {
    'odm/lib64/hw/camera.qcom.so': blob_fixup()
        .call(fix_camx_pipeline_destroy, need_tmp_dir=False)
        .add_needed('libprocessgroup_shim.so'),
    (
        'odm/etc/camera/enhance_motiontuning.xml',
        'odm/etc/camera/night_motiontuning.xml',
        'odm/etc/camera/motiontuning.xml'
    ): blob_fixup()
        .regex_replace('xml=version', 'xml version'),
    (
        'odm/lib64/libcamxcommonutils.so',
        'vendor/lib64/libcameraopt.so',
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
    for service, size_fixup in c2_store_fixups.items():
        fixup = blob_fixup()
        fixup.merge(common_module.blob_fixups[service])
        fixup.merge(size_fixup)
        common_module.blob_fixups[service] = fixup
    common_module.blob_fixups['vendor/etc/sensors/hals.conf'] = blob_fixup().regex_replace(
        r'(?m)^sensors[.]qsh[.]so$', 'sensors.qsh.manet.so'
    )
    utils = ExtractUtils(module, [common_module])
    utils.run()
