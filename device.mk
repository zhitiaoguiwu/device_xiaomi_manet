
#
# Copyright (C) 2023 The Android Open Source Project
#
# SPDX-License-Identifier: Apache-2.0
#

# Override the shared display ID and sensor list before inheriting common files.
# Android keeps the first copy rule for each destination.
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/display/display_id_4630947256895775107.xml:$(TARGET_COPY_OUT_VENDOR)/etc/displayconfig/display_id_4630947256895775107.xml \
    $(LOCAL_PATH)/configs/sensors/hals.conf:$(TARGET_COPY_OUT_VENDOR)/etc/sensors/hals.conf

# Inherit from sm8650-common
$(call inherit-product, device/xiaomi/sm8650-common/common.mk)

# Get non-open-source specific aspects
$(call inherit-product, vendor/xiaomi/manet/manet-vendor.mk)

# Optional stock camera
ifneq ($(wildcard vendor/xiaomi/manet-camera/manet-camera-vendor.mk),)
$(call inherit-product-if-exists, device/xiaomi/manet-camera/device.mk)
endif

# Audio
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/audio/mixer_paths_pineapple_mtp.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio/sku_pineapple/mixer_paths_pineapple_mtp.xml \
    $(LOCAL_PATH)/configs/audio/resourcemanager_pineapple_mtp_vendor.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio/sku_pineapple/resourcemanager_pineapple_mtp.xml \
    $(LOCAL_PATH)/configs/audio/mixer_paths_pineapple_mtp.xml:$(TARGET_COPY_OUT_ODM)/etc/audio/sku_pineapple/mixer_paths_pineapple_mtp.xml \
    $(LOCAL_PATH)/configs/audio/resourcemanager_pineapple_mtp.xml:$(TARGET_COPY_OUT_ODM)/etc/audio/sku_pineapple/resourcemanager_pineapple_mtp.xml \
    $(LOCAL_PATH)/configs/audio/mixer_paths_overlay_static.xml:$(TARGET_COPY_OUT_ODM)/etc/audio/sku_pineapple/mixer_paths_overlay_static.xml

# Only the stock composer registers IMiHwcExtension. Regenerate vendor
# makefiles after switching stacks (see README).
ifneq ($(wildcard device/xiaomi/manet/stock-hwc),)
PRODUCT_PACKAGES += manet_mihwcextension.xml
else
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/display/sdm_display_resolution_extn.xml:$(TARGET_COPY_OUT_VENDOR)/etc/display/sdm_display_resolution_extn.xml
endif

PRODUCT_PACKAGES += \
    vendor.qti.hardware.display.composer-service.rc \
    vendor.qti.hardware.display.composer-service.xml

PRODUCT_COPY_FILES += \
    hardware/qcom-caf/sm8650/display/config/perf_hint_threshold.xml:$(TARGET_COPY_OUT_VENDOR)/etc/display/perf_hint_threshold.xml \
    $(LOCAL_PATH)/configs/display/spr_cfg_xiaomi_n11u_42_02_0a_cmd_mode_dsc_dsi_panel.xml:$(TARGET_COPY_OUT_VENDOR)/etc/spr_cfg_xiaomi_n11u_42_02_0a_cmd_mode_dsc_dsi_panel.xml

# Face unlock
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/init/miface.rc:$(TARGET_COPY_OUT_ODM)/etc/init/miface.rc \
    frameworks/native/data/etc/android.hardware.biometrics.face.xml:$(TARGET_COPY_OUT_ODM)/etc/permissions/android.hardware.biometrics.face.xml

# Fingerprint
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/init/ueventd.manet.rc:$(TARGET_COPY_OUT_VENDOR)/etc/ueventd.qcom.userdebug.rc

# Sensors
PRODUCT_PACKAGES += \
    lightnotifier.xiaomi \
    sensors.qsh.manet

# Soong namespaces
PRODUCT_SOONG_NAMESPACES += \
    $(LOCAL_PATH)

# Overlays
PRODUCT_PACKAGES += \
    ApertureResManet \
    FrameworksResManet \
    NetworkStackResManet \
    SettingsOverlayManet \
    SettingsProviderResManet \
    SystemUIResManet

# Recovery
$(call soong_config_set_bool,recovery,target_recovery_uses_qti_drm,true)

# Haptics
PRODUCT_PACKAGES += vendor.qti.hardware.vibrator.service.manet

# GT9916R report rate
PRODUCT_PACKAGES += vendor.lineage.touch-service.xiaomi
$(call soong_config_set,XIAOMI_TOUCH,HIGH_TOUCH_POLLING_PATH,/sys/bus/platform/devices/goodix_ts.0/switch_report_rate)
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/init/init.manet.touch.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.manet.touch.rc
