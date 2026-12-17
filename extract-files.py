#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
#
# SPDX-FileCopyrightText: 2024 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

from os import path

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
from extract_utils.tools import android_root
from extract_utils.utils import import_module as import_py_module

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

blob_fixups: blob_fixups_user_type = {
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

if __name__ == '__main__':
    common_script = import_py_module(
        'xiaomi_sm8650-common',
        path.join(
            android_root,
            'device',
            'xiaomi',
            'sm8650-common',
            'extract-files.py',
        ),
    )
    assert common_script is not None
    common_module = common_script.create_module(
        include_legacy=False,
        extra_file_lists=[
            path.join(
                module.device_path,
                'proprietary-files-common-os4.txt',
            ),
        ],
    )
    common_module.blob_fixups['vendor/etc/sensors/hals.conf'] = blob_fixup().regex_replace(
        r'(?m)^sensors[.]qsh[.]so$', 'sensors.qsh.manet.so'
    )
    utils = ExtractUtils(module, [common_module])
    utils.run()
