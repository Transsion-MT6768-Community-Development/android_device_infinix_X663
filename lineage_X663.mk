# SPDX-License-Identifier: Apache-2.0
# Copyright (C) 2026 ALBINsRAJ2025

# GMS: crDroid 13 pulls GMS from vendor/partner_gms when WITH_GMS=true
# (see vendor/lineage/config/partner_gms.mk). vendor/partner_gms is a separate
# repository and is not part of this device tree.
WITH_GMS ?= false

# Must be set before inheriting vendor/lineage/config/common.mk, which reads
# it to generate ro.com.google.clientidbase.
PRODUCT_GMS_CLIENTID_BASE := android-infinix

$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)
$(call inherit-product, vendor/lineage/config/common_full_phone.mk)
$(call inherit-product, device/infinix/X663/device.mk)

# GApps: prebuilt BiTGApps Core arm64-13 in vendor/gapps
# (android_vendor_gapps branch arm64-13). Product makefiles are parsed before
# BoardConfig.mk, so this product-side switch is the effective default.
WITH_GAPPS ?= true
ifeq ($(WITH_GAPPS),true)
$(call inherit-product, vendor/gapps/arm64/arm64-vendor.mk)
endif

DEVICE_PACKAGE_OVERLAYS += device/infinix/X663/overlay-lineage

PRODUCT_PACKAGES := $(filter-out apns-conf.xml,$(PRODUCT_PACKAGES))

PRODUCT_NAME := lineage_X663
PRODUCT_DEVICE := X663
PRODUCT_BRAND := Infinix
PRODUCT_MODEL := Infinix X663
PRODUCT_MANUFACTURER := INFINIX MOBILITY LIMITED
