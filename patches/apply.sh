#!/bin/bash
set -u

TOP="${ANDROID_BUILD_TOP:-$(cd "$(dirname "$0")/../../../.." && pwd)}"
HERE="$(cd "$(dirname "$0")" && pwd)"

apply_dir() {
    src="$1"
    dir="$2"
    if [ ! -d "${src}" ]; then
        echo "apply.sh: ${src} is missing" >&2
        exit 1
    fi
    for p in "${dir}"/*.patch; do
        [ -e "${p}" ] || continue
        name="$(basename "${p}")"
        if git -C "${src}" apply --check "${p}" 2>/dev/null; then
            git -C "${src}" apply "${p}" || exit 1
            echo "applied ${name}"
        elif git -C "${src}" apply --check --reverse "${p}" 2>/dev/null; then
            echo "already applied ${name}"
        else
            echo "apply.sh: cannot apply ${name} in ${src}" >&2
            exit 1
        fi
    done
}

apply_dir "${TOP}/build/make" "${HERE}/build_make"
apply_dir "${TOP}/system/core" "${HERE}/system_core"
apply_dir "${TOP}/system/bpf" "${HERE}/system_bpf"
apply_dir "${TOP}/system/apex" "${HERE}/system_apex"
apply_dir "${TOP}/frameworks/base" "${HERE}/frameworks_base"
apply_dir "${TOP}/packages/apps/CarrierConfig" "${HERE}/packages_apps_CarrierConfig"
apply_dir "${TOP}/bootable/recovery" "${HERE}/bootable_recovery"
apply_dir "${TOP}/system/update_engine" "${HERE}/system_update_engine"
