# Platform sepolicy prebuilts (API 31.0)

X663 ships an Android 12 vendor policy (`BOARD_SEPOLICY_VERS := 31.0`) while
the platform is Android 13 (SELinux policy 33.0). Android 13's Soong policy
build expects a device upgrading from an older vendor API level to supply
prebuilt copies of the platform-side policy inputs that are compiled into the
vendor policy:

- `31.0/vendor` -> `BOARD_PLAT_VENDOR_POLICY`
- `31.0/reqd_mask` -> `BOARD_REQD_MASK_POLICY`

Both directories are a snapshot of AOSP `system/sepolicy` at tag
`android-12.0.0_r1` (Apache-2.0), fetched from
`https://android.googlesource.com/platform/system/sepolicy`, with the
mechanical normalizations noted below:

- `vendor/` from `+archive/refs/tags/android-12.0.0_r1/vendor.tar.gz`
- `reqd_mask/` from `+archive/refs/tags/android-12.0.0_r1/reqd_mask.tar.gz`

The four `reqd_mask` symlinks (`access_vectors`, `mls_decl`, `mls_macros`,
`security_classes`) are stored as regular files containing the same content as
their `../private` targets so the device tree does not contain broken symlinks.
Five vendor `.te` files had an extra blank line at EOF removed; policy content
is otherwise unchanged.

These are not device policy; device vendor rules stay in `sepolicy/` and
`sepolicy_recovery/`, and device product rules stay in `sepolicy_product/`.
Do not edit the snapshot. If `BOARD_SEPOLICY_VERS` changes, replace these
directories with the matching AOSP release snapshot.
