# LineageOS device tree for Redmi K70 Pro (`manet`)

This repository contains the LineageOS device configuration for the Redmi K70 Pro
(`23117RK66C`) on the Qualcomm SM8650 platform. The `lineage_manet` product
inherits its shared configuration from `device/xiaomi/sm8650-common`.

## Device specifications

| Feature | Specification |
| :--- | :--- |
| Chipset | Qualcomm Snapdragon 8 Gen 3 (SM8650-AB, 4 nm) |
| CPU | 1 × Cortex-X4 at 3.3 GHz<br>3 × Cortex-A720 at 3.2 GHz<br>2 × Cortex-A720 at 3.0 GHz<br>2 × Cortex-A520 at 2.3 GHz |
| GPU | Adreno 750 |
| RAM (LPDDR5X) | 12 GB / 16 GB / 24 GB |
| Storage (UFS 4.0) | 256 GB / 512 GB / 1 TB |
| Display | 6.67-inch AMOLED, 3200 × 1440, 120 Hz |
| Rear cameras | 50 MP main (f/1.6, OIS)<br>50 MP telephoto (2× optical zoom)<br>12 MP ultrawide |
| Front camera | 16 MP |
| Battery | 5,000 mAh (typical), 120 W wired charging |
| Dimensions | 160.86 × 74.95 × 8.21 mm |
| Launch software | HyperOS (Android 14) |
| Announced | November 29, 2023 |
| First sale in China | December 1, 2023 |

[Official specifications (Chinese)](https://www.mi.com/redmi-k70-pro/specs)

<p align="center">
  <img src="https://miot-store.com/cdn/shop/products/EDA0060526_B1_ad5cae5c-312c-49b7-8011-cdafd44ec26e_1024x.jpg?v=1704189797" alt="Redmi K70 Pro" width="360">
</p>

## Display stack

The default QTI source composer reads the N11U scaling table from
`/vendor/etc/display/sdm_display_resolution_extn.xml`. It can expose
1080 × 2400 at 420 dpi and 1440 × 3200 at 560 dpi with the same panel timing.
Both modes have the same aspect ratio, so the default SDM aspect ratio limit
is sufficient. Settings owns mode selection when both sizes are advertised.
XiaomiParts enables its reversible render-size dialog on single-size builds.

The Xiaomi composer provides IMiHwcExtension for Xiaomi display clients.
To test it, create the local marker `device/xiaomi/manet/stock-hwc` before
extracting blobs. Remove the marker to return to the source composer.
After either change, run `./extract-files.py /path/to/manet-dump` from this
directory. If all blobs for the selected stack are already present in
`vendor/xiaomi`, `./setup-makefiles.py` is sufficient. Regenerate the
shared vendor makefiles before building another SM8650 device.

For a test build, check the following after boot.

* Inspect the internal display in `adb shell dumpsys display` for both
  sizes. A forced size in `wm size` alone does not confirm a new HWC mode.
* Switch both ways from Settings and check refresh rates, display zoom,
  the status bar, lock screen fingerprint alignment and suspend/resume.
* Check face enrollment and unlock, protected video, HDR and screen capture
  with the selected composer. The source composer lacks IMiHwcExtension.

## Haptics

The Manet service adapts the QTI open-loop HAL and Xiaomi effect library
from the Houji device tree at `8b281b3`. It loads Manet's six stock RTP
files and synthesizes missing primitives for the 170 Hz LRA. The PM8550B
driver retains Manet's voltage and calibration limits. Check the advertised
effects in `adb shell dumpsys vibrator_manager` and exercise text selection,
scroll ticks, a double click and notification vibration.

## Goodix touch reporting

In Settings > Display, high touch polling selects 480 Hz on the GT9916R.
The default is 240 Hz. The Lineage touch HAL uses
`/sys/bus/platform/devices/goodix_ts.0/switch_report_rate` (0 or 1).
While a finger is down or the panel sleeps, the node shows the queued
request. After application it shows the last verified mode. Manet enables
a one-shot HAL readback after each request and another on a late driver
failure (`MANET_REPORT_FAILED=1`). A failed read leaves the preference alone.

Build the matching frameworks/base, lineage-sdk, Settings and Manet overlay
together with the Goodix module in vendor_dlkm and recovery. Test idle
switching by turning high polling off, waiting several seconds without
touching the panel, then turning it on again. Repeat after wake. Check
the switch and node after releasing the screen.

To verify effective reporting, compare successive SYN_REPORT
timestamps during continuous finger motion at each setting, then repeat
after screen-off and wake. A command acknowledgement alone cannot measure
the delivered event rate.
