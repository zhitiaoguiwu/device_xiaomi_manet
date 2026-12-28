# SPDX-License-Identifier: Apache-2.0

ifeq ($(TARGET_DEVICE),manet)
# Lineage builds external modules from the Image recipe. Track the Goodix
# inputs here so an incremental build cannot reuse the previous report ABI.
manet_touch_dir := $(TARGET_KERNEL_EXT_MODULE_ROOT)/qcom/opensource/touch-drivers
$(TARGET_OUT_INTERMEDIATES)/KERNEL_OBJ/arch/arm64/boot/$(BOARD_KERNEL_IMAGE_NAME): \
    $(manet_touch_dir)/Kbuild \
    $(wildcard $(manet_touch_dir)/goodix_berlin_driver/*.[ch]) \
    $(wildcard $(manet_touch_dir)/xiaomi_touch/*.[ch])
endif
