<p align="center">
  <img src="https://raw.githubusercontent.com/Transsion-MT6768-Community-Development/android_device_infinix_X663/crdroid-13/assets/banner.png" width="100%" alt="crDroid Banner"/>
</p>

# 📱 Infinix Note 11 X663

**Device tree for the Infinix Note 11 — MediaTek MT6768 / Helio G88 (MT6769H), crDroid Android 13.**

<p align="center">
  <img src="assets/infinix-note-11-x663-github.png" alt="Infinix Note 11 X663" width="800" style="border-radius: 14px; box-shadow: 0 18px 40px rgba(0,0,0,0.45);" />
</p>

---

## Device Specifications

| | |
| --- | --- |
| **Model** | Infinix Note 11 (X663) |
| **SoC** | MediaTek MT6768 / Helio G88 (MT6769H) (2× Cortex-A75 + 6× Cortex-A55) |
| **Display** | 6.7" 1080×2400, 60 Hz, density 480 |
| **Stock ROM** | XOS 10.6.0, Android 12, `X663-H6915ABCEFGHIO-S-GL-230918V670` |
| **Partitions** | Virtual A/B, dynamic (`system`, `system_ext`, `product`, `vendor`); stock `odm`, `odm_dlkm` and `vendor_dlkm` content lives inside `vendor/` |
| **First API level** | 30 |
| **Vendor VNDK** | 31 |
| **Kernel** | Prebuilt `kernel/Image.gz` (no kernel source tree used) |

## 🚦 Current State / Status

- **Target**: crDroid Android 13 (`crdroid-13` branch). Android 12 / LineageOS 19.1 is abandoned and no longer built or tested.
- **Build**: crDroid Android 13 builds complete on the build VM; on-device runtime verification is in progress and follows the fixes in this tree.
- **Recovery**: ROM builds use recovery-as-boot with a custom `/init` redirector; TWRP is a header-v3 `vendor_boot` image.

## 🔨 Build

Build with the crDroid Android 13 manifest, cloning the device and vendor repositories on `crdroid-13`:

```bash
mkdir -p ~/android/crdroid
cd ~/android/crdroid

repo init -u https://github.com/crdroidandroid/android.git -b 13.0 --git-lfs
repo sync -c -j$(nproc --all) --force-sync --no-clone-bundle --no-tags

git clone https://github.com/Transsion-MT6768-Community-Development/android_device_infinix_X663 \
    -b crdroid-13 device/infinix/X663
git clone https://github.com/Transsion-MT6768-Community-Development/android_vendor_infinix_X663 \
    -b crdroid-13 vendor/infinix/X663
git clone -b arm64-13 https://github.com/Transsion-MT6768-Community-Development/android_vendor_gapps.git vendor/gapps

source build/envsetup.sh
lunch lineage_X663-userdebug
mka bacon -j$(nproc --all)
```

The prebuilt kernel payload (`Image.gz`, `dtb/`, `dtbo.img`, `defconfig`) ships inside
this tree under `kernel/`, so no kernel repository is needed. `vendorsetup.sh` runs
`patches/apply.sh` automatically when the build environment is loaded; if a platform
patch fails to apply, fix or rebase it before building rather than building unpatched.

Builds include prebuilt BiTGApps Core arm64-13 from `vendor/gapps` by default
(`WITH_GAPPS ?= true`, also set in `BoardConfig.mk`). Clone
`android_vendor_gapps` branch `arm64-13` with `git-lfs` installed; disable
GApps with `WITH_GAPPS=false` (run `mka installclean` when switching an existing
output tree). crDroid's `WITH_GMS` path (`vendor/partner_gms`) remains off
(`WITH_GMS ?= false`) because this package is integrated through
`vendor/gapps`; GApps are for private use and are not redistributable with
public ROM releases.

### Virtual A/B compression switch

Compressed Virtual A/B snapshots are **on by default** to match stock, with
userspace snapshots enabled and without io_uring:

```bash
# Default: compressed Virtual A/B (stock behavior)
mka bacon

# Debug build: plain Virtual A/B without compression retrofit
X663_VABC=false mka bacon
```

## 🧭 Recovery and `vendor_boot` redirector

- Stock boot uses a header-v2 boot image with a `first_stage_ramdisk` (recovery-as-boot).
- The Lineage recovery ramdisk installs a freestanding C redirector as `/init`, replacing
  the `/init` symlink. It preserves argv and execs `/system/bin/init` for normal boots.
- Normal boot is selected by `androidboot.force_normal_boot=1`; offline charger mode
  (`androidboot.mode=charger`) also goes directly to Lineage init. Magisk-patched boot
  images are detected and `patch_init_binary()` redirects the init binary to `/data/magiskinit`.
- For recovery boots, the redirector finds `vendor_boot_<slot>` in sysfs, validates its
  header-v3 `VNDRBOOT` ramdisk, extracts it to `/twrp_root`, and starts TWRP in a chroot.
- A boot-attempt counter is stored in `/metadata/x663-twrp-attempts`. Three consecutive
  failed TWRP hand-offs fall back to Lineage init; TWRP clears the counter from
  `x663-twrp-boot-success.sh` once `ro.twrp.boot=1` is set and `/metadata` is available.
- The TWRP header-v3 image is flashed to **both** `vendor_boot_a` and `vendor_boot_b`:

```bash
fastboot flash vendor_boot_a vendor_boot.img
fastboot flash vendor_boot_b vendor_boot.img
```

`vendor_boot` is intentionally not listed in `AB_OTA_PARTITIONS`, so OTA payloads do
not overwrite the TWRP carrier.

## ⚠️ Development keys and recovery ADB

Development builds use AOSP public test keys for AVB and leave recovery ADB open.
That is acceptable for bring-up only; sign public release builds with project-owned keys.

## 📝 Commit conventions

- One atomic commit per single logical change; push every commit immediately to `origin`.
- Do not add explanatory lines/comments about an error or fix to source files; keep diagnostic context in the commit message only.
- Commit message format (first line is the short commit heading):

```text
<short commit heading>

Error message / why : <observed error/failure and root cause, or N/A>
Files changes : <repo-relative paths>
Why/fix (explanation) : <exact fix and verification>
```

## ⚖️ Licensing

Original device-tree files are licensed under **Apache-2.0** (see `LICENSE` and `NOTICE`).
