#
# Copyright (C) 2024 The Android Open Source Project
#
# SPDX-License-Identifier: Apache-2.0
#

# Inherit from products. Most specific first.
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit_only.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)

# Inherit some common Lineage stuff.
UWU_DEVICE_TYPE := phone
UWU_SUPPORTS_TELEPHONY := true
UWU_MAINTAINER := 纸条贵物
$(call inherit-product, vendor/uwu/config/common.mk)

# Inherit from manet device.
$(call inherit-product, device/xiaomi/manet/device.mk)

## Device identifier
PRODUCT_DEVICE := manet
PRODUCT_NAME := uwu_manet
PRODUCT_BRAND := Redmi
PRODUCT_MODEL := 23117RK66C
PRODUCT_MANUFACTURER := Xiaomi

PRODUCT_BUILD_PROP_OVERRIDES += \
    BuildDesc="manet-user 17 CP2A.260605.016 OS4.0.2.0.XNMCNXM release-keys" \
    BuildFingerprint=Redmi/manet/manet:17/CP2A.260605.016/17OS4.0.261203.114106574.QCPECN.S:user/release-keys

PRODUCT_ODM_PROPERTIES += \
    ro.odm.build.fingerprint=Redmi/manet/manet:14/UKQ1.240624.001/OS4.0.2.0.XNMCN:user/release-keys
PRODUCT_VENDOR_PROPERTIES += \
    ro.vendor.build.fingerprint=Redmi/manet/manet:14/UKQ1.240624.001/OS4.0.2.0.XNMCN:user/release-keys

# GMS
PRODUCT_GMS_CLIENTID_BASE := android-xiaomi

# Ask SetupWizard to launch the dedicated fingerprint setup intent.
PRODUCT_PRODUCT_PROPERTIES += \
    setupwizard.feature.use_biometric_lock=false

# Prefer V2 for implicit setup requests. Settings also launches V1 explicitly.
PRODUCT_RELEASE_CONFIG_MAPS += device/xiaomi/manet/configs/release/release_config_map.textproto
PRODUCT_COPY_FILES += \
    device/xiaomi/manet/configs/fingerprint-preferred.xml:$(TARGET_COPY_OUT_PRODUCT)/etc/preferred-apps/manet-fingerprint.xml
