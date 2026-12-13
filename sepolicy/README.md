# Vendor SELinux policy (port)

The stock vendor policy is MediaTek's Android 12 policy (version 31) plus the
vendor rules. Only the vendor rules are in the device's vendor tree. AOSP 12
compiles the vendor policy from `.te` sources in
`BOARD_VENDOR_SEPOLICY_DIRS`; a prebuilt `vendor_sepolicy.cil` cannot be fed
into the policy build.

## Contents

```
sepolicy/
├── README.md              this file
├── convert_cil_to_te.py   converts the stock vendor_sepolicy.cil to .te
├── aosp_provided_types.txt  AOSP 12.1 types (declarations to skip)
├── aosp_provided_attrs.txt  AOSP 12.1 attributes (declarations to skip)
├── vendor.te              the converted vendor policy
└── mtk_platform.te        MTK platform symbols to add (currently empty)
```

## Conversion

```bash
python3 sepolicy/convert_cil_to_te.py \
    /sdcard/x663project/stock_firmware/unpacked/sepolicy/vendor_sepolicy.cil \
    sepolicy/vendor.te \
    --types sepolicy/aosp_provided_types.txt \
    --attrs sepolicy/aosp_provided_attrs.txt
```

Keeps every `allow`/`dontaudit`/`allowxperm`/`type_transition`/`genfscon`
rule; skips AOSP 12.1-declared types (124) and attributes (8); drops
`neverallow` (AOSP runs that check), `roletype` (single role `r`) and
`typealias` (expanded). Verified by rule equivalence: 8,948 rules and 919
genfscon/type_transition statements, 0 missing / 0 extra.

## Enabling

`BoardConfig.mk` gates the port:

```make
X663_SEPOLICY_PORT ?= false

X663_SEPOLICY_DIRS :=
ifeq ($(X663_SEPOLICY_PORT),true)
X663_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy
endif
BOARD_VENDOR_SEPOLICY_DIRS := $(X663_SEPOLICY_DIRS)
```

`BOARD_SEPOLICY_VERS := 31.0` is set unconditionally in `BoardConfig.mk`: the
stock vendor policy and the stock vendor manifest are both version 31.0, and
the mixed build (platform 32.0, vendor 31.0) compiles the ported policy against
`prebuilts/api/31.0`.

## Mixed-build compat

The mixed 31.0 vendor check also reads Lineage's current `system_ext` public
policy (32.0). Two attributes from `system/sepolicy/public/attributes` are new
in 32.0 and missing from the 31.0 prebuilts:

| Attribute | Used by |
| --- | --- |
| `sdcard_posix_contextmount_type` | `device/lineage/sepolicy/common/private/file.te` |
| `hal_service_type` | `device/lineage/sepolicy/common/dynamic/service.te` |

`sepolicy_compat/public/attributes` declares both and `BoardConfig.mk`
prepends that directory:

```make
BOARD_SYSTEM_EXT_PUBLIC_PREBUILT_DIRS = $(DEVICE_PATH)/sepolicy_compat/public $(SYSTEM_EXT_PUBLIC_POLICY)
```

The variable is recursive on purpose: it is read after
`SYSTEM_EXT_PUBLIC_POLICY` is filled in, so the Lineage `system_ext` public
policy stays in the list. Only mixed builds read it; normal builds never see
the directory. The two attributes above are the complete set: every identifier
used by the `system_ext` public policy and by the 32.0
`system/sepolicy/vendor` sources resolves against the 31.0 prebuilts.

No 31.0 `system_ext` private prebuilt exists. The mixed 31.0 vendor check must
not apply the 31.0 neverallows to the 32.0 `system_ext` rules, so
`BoardConfig.mk` points the private input at an empty directory:

```make
BOARD_SYSTEM_EXT_PRIVATE_PREBUILT_DIRS := $(DEVICE_PATH)/sepolicy_compat/empty
```

The 32.0 `sepolicy_neverallows` check still compiles the current `system_ext`
policy and validates it against the 32.0 neverallows.

## Build-time neverallow assertions

Both checks run in every variant; `SELINUX_IGNORE_NEVERALLOWS` is not set.

- `sepolicy_neverallows` (32.0) compiles platform, `system_ext` and product
  policy. It includes `allow vold sdcard_posix:filesystem relabelto` and the
  32.0 `-sdcard_posix_contextmount_type` exemption, and passes.
- `sepolicy_neverallows_vendor` (31.0) compiles `BOARD_VENDOR_SEPOLICY_DIRS`
  against `prebuilts/api/31.0`. Its private prebuilt input is empty, so the
  32.0 `system_ext` rules are not re-checked against the 31.0 neverallows.

`system_suspend` reads the wakeup directories as `sysfs_wakeup`: the seven
`sepolicy_product/genfs_contexts` lines label them, and AOSP's
`r_dir_file(system_suspend, sysfs_wakeup)` supplies the access. The broad
`sysfs`, `sysfs_extcon`, `sysfs_rtc` and `sysfs_batteryinfo` grants are gone.

Off (default): platform policy + AOSP generic vendor policy; the missing
vendor rules appear as `avc: denied`. On: compile `vendor.te`; the first build
reports the symbols only MTK's platform policy provided, and they go into
`mtk_platform.te` (with the log line), one by one.
