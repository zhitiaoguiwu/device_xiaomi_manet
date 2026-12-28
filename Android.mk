# SPDX-License-Identifier: Apache-2.0

ifeq ($(TARGET_DEVICE),manet)
# Lineage builds external modules from the Image recipe. Track the Goodix
# inputs here so an incremental build cannot reuse the previous report ABI.
manet_touch_dir := $(TARGET_KERNEL_EXT_MODULE_ROOT)/qcom/opensource/touch-drivers
$(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/arch/arm64/boot/$(BOARD_KERNEL_IMAGE_NAME): \
    $(manet_touch_dir)/Kbuild \
    $(wildcard $(manet_touch_dir)/goodix_berlin_driver/*.[ch]) \
    $(wildcard $(manet_touch_dir)/xiaomi_touch/*.[ch])

# The QCOM merge step produces the panel overlay while building dtb.img.
# Repack dtbo.img even if the base DTB bytes did not change.
manet_panel_dir := kernel/xiaomi/sm8650-devicetrees/qcom/display/display
$(PRODUCT_OUT)/dtb.img $(TARGET_OUT_INTERMEDIATES)/DTBO_OBJ/arch/arm64/boot/dtbo.img: \
    $(manet_panel_dir)/manet-sde-display-mtp-overlay.dts \
    $(manet_panel_dir)/manet-sde-display.dtsi \
    $(wildcard $(manet_panel_dir)/dsi-panel-n11u-*.dtsi)
endif
