#
# Copyright (C) 2023 The Android Open Source Project
#
# SPDX-License-Identifier: Apache-2.0
#

DEVICE_PATH := device/xiaomi/manet

# Keep Manet's module lists and touch driver local to this device.
KERNEL_MODULES_CONFIG := $(DEVICE_PATH)/configs/modules
TOUCH_DRIVER_EXT_MODULE := qcom/opensource/touch-drivers

# Inherit from sm8650-common
include device/xiaomi/sm8650-common/BoardConfigCommon.mk

# Display
TARGET_SCREEN_WIDTH := 1440
TARGET_SCREEN_HEIGHT := 3200
TARGET_SCREEN_DENSITY := 560

# Manet uses the partition geometry from its stock firmware.
BOARD_DTBOIMG_PARTITION_SIZE := 20971520
BOARD_SUPER_PARTITION_SIZE := 9126805504
BOARD_QTI_DYNAMIC_PARTITIONS_SIZE := 9116319744

# Kernel
TARGET_KERNEL_CLANG_VERSION := r596125
TARGET_KERNEL_CONFIG += \
    vendor/xiaomi/sm8650_GKI.config \
    vendor/manet_GKI.config

# Power
$(call soong_config_set,power_libperfmgr,manet_touch_abi,true)

# XiaomiParts: N11U uses PWM. Keep the render-size picker for single-mode HALs.
$(call soong_config_set,xiaomi_parts,manet,true)

# Fingerprint
$(call soong_config_set,XIAOMI_BIOMETRICS_FINGERPRINT,MANET_LHBM,true)

# OTA
TARGET_OTA_ASSERT_DEVICE := manet

# Properties
TARGET_ODM_PROP += $(DEVICE_PATH)/configs/properties/odm.prop

# SEPolicy
BOARD_VENDOR_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/vendor

# VINTF
DEVICE_MANIFEST_PINEAPPLE_FILES += vendor/qcom/opensource/vibrator/aidl/vendor.qti.hardware.vibrator.service.xml
DEVICE_FRAMEWORK_COMPATIBILITY_MATRIX_FILE += hardware/xiaomi/vintf/xiaomi_framework_compatibility_matrix.xml

# Optional stock camera
ifneq ($(wildcard vendor/xiaomi/manet-camera/manet-camera-vendor.mk),)
-include device/xiaomi/manet-camera/BoardConfig.mk
endif

# Inherit from the proprietary version
include vendor/xiaomi/manet/BoardConfigVendor.mk
