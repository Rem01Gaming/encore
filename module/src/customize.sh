#
# Copyright (C) 2024-2026 Rem01Gaming
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

# shellcheck disable=SC1091,SC2034,SC2317
SKIPUNZIP=1
SOC=0

MODULE_CONFIG="/data/adb/.config/encore"

make_node() {
	[ ! -f "$2" ] && echo "$1" >"$2"
}

make_dir() {
	[ ! -d "$1" ] && mkdir -p "$1"
}

abort_unsupported_arch() {
	ui_print "*********************************************************"
	ui_print "! Unsupported Architecture: $ARCH"
	ui_print "! Your CPU architecture is not supported by Encore Tweaks."
	abort "*********************************************************"
}

abort_corrupted() {
	ui_print "*********************************************************"
	ui_print "! Unable to extract verify.sh!"
	ui_print "! Installation aborted. The module may be corrupted."
	ui_print "! Please re-download and try again."
	abort "*********************************************************"
}

abort_gamelist_error() {
	ui_print "*********************************************************"
	ui_print "! Failed to initialize gamelist!"
	ui_print "! Installation aborted."
	abort "*********************************************************"
}

abort_android_version() {
	ui_print "*********************************************************"
	ui_print "! Your Android Version is not supported!"
	ui_print "! Please use Android 10 (Q) or higher."
	ui_print "! Installation aborted."
	abort "*********************************************************"
}

soc_recognition_extra() {
	[ -d /sys/class/kgsl/kgsl-3d0/devfreq ] && {
		SOC=2
		ui_print "- Implementing tweaks for Snapdragon"
		return 0
	}

	[ -d /sys/devices/platform/kgsl-2d0.0/kgsl ] && {
		SOC=2
		ui_print "- Implementing tweaks for Snapdragon"
		return 0
	}

	[ -d /sys/kernel/ged/hal ] && {
		SOC=1
		ui_print "- Implementing tweaks for MediaTek"
		return 0
	}

	[ -d /sys/kernel/tegra_gpu ] && {
		SOC=6
		ui_print "- Implementing tweaks for Nvidia Tegra"
		return 0
	}

	return 1
}

get_soc_getprop() {
	SOC_PROP="
ro.board.platform
ro.soc.model
ro.hardware
ro.chipname
ro.hardware.chipname
ro.vendor.soc.model.external_name
ro.vendor.qti.soc_name
ro.vendor.soc.model.part_name
ro.vendor.soc.model
"

	for prop in $SOC_PROP; do
		getprop "$prop"
	done
}

recognize_soc() {
	case "$1" in
	*mt* | *MT*) SOC=1 ;;
	*sm* | *qcom* | *SM* | *QCOM* | *Qualcomm*) SOC=2 ;;
	*exynos* | *Exynos* | *EXYNOS* | *universal* | *samsung* | *erd* | *s5e*) SOC=3 ;;
	*Unisoc* | *unisoc* | *ums* | *UNISOC* | *sp* | *SC*) SOC=4 ;;
	*gs* | *Tensor* | *tensor*) SOC=5 ;;
	*kirin*) SOC=7 ;;
	esac

	case "$SOC" in
	1) ui_print "- Implementing tweaks for MediaTek" ;;
	2) ui_print "- Implementing tweaks for Snapdragon" ;;
	3) ui_print "- Implementing tweaks for Exynos" ;;
	4) ui_print "- Implementing tweaks for Unisoc" ;;
	5) ui_print "- Implementing tweaks for Google Tensor" ;;
	6) ui_print "- Implementing tweaks for Nvidia Tegra" ;;
	7) ui_print "- Implementing tweaks for Kirin" ;;
	0) return 1 ;;
	esac
}

# Vol up   = ret 0
# Vol down = ret 1
volume_key_selector() {
	"$MODPATH/bin/encored" volume_key_selector
}

generate_gamelist() {
  extract "$ZIPFILE" 'gamelist.txt' "$MODULE_CONFIG"
  "$MODPATH/bin/encored" setup_gamelist "$MODULE_CONFIG/gamelist.txt"
  exit_code=$?

  rm -f "$MODULE_CONFIG/gamelist.txt"
  [ $exit_code -gt 0 ] && abort_gamelist_error
}

format_kmi() {
	case "$1" in
	android17-6.18)
		if [ -n "$2" ] && [ "$2" -lt 6 ]; then
			echo "$1-kg5"
		else
			echo "$1-kg6"
		fi
		;;
	*) echo "$1" ;;
	esac
}

parse_kmi() {
	ver="$(echo "$1" | grep -oE '^[0-9]+\.[0-9]+' | head -n1)"
	tag="$(echo "$1" | grep -oE 'android[0-9]+(-[0-9]+([^0-9A-Za-z]|$))?' | head -n1)"
	[ -n "$ver" ] && [ -n "$tag" ] || return 1
	gen="$(echo "$tag" | sed -nE 's/^android[0-9]+-([0-9]+).*/\1/p')"
	format_kmi "${tag%%-*}-$ver" "$gen"
}


kmi_from_modules() {
	[ -n "$1" ] || return 1

	dirs="$(for dir in /vendor/lib/modules /vendor_dlkm/lib/modules /system_dlkm/lib/modules; do
		[ -d "$dir" ] && readlink -f "$dir"
	done | sort -u)"
	[ -n "$dirs" ] || return 1

	# shellcheck disable=SC2086
	vermagic="$(find $dirs -name '*.ko' -exec cat {} + 2>/dev/null |
		tr '\0' '\n' |
		grep -a -m1 "^vermagic=$1\.[^ ]*android[0-9]")"
	parse_kmi "${vermagic#vermagic=}"
}

detect_kmi() {
	release="$(uname -r)"
	parse_kmi "$release" && return

	running="$(echo "$release" | grep -oE '^[0-9]+\.[0-9]+' | head -n1)"
	kmi="$(kmi_from_modules "$running")"
	[ -n "$kmi" ] && echo "$kmi" && return

	case "$running" in
	6.1) echo "android14-6.1" ;;
	6.6) echo "android15-6.6" ;;
	6.12) echo "android16-6.12" ;;
	6.18) format_kmi "android17-6.18" ;;
	esac
}

install_fas_lkm() {
	[ "$ARCH" = "arm64" ] || return 0

	kmi="$(detect_kmi)"
	lkm_tmp="$TMPDIR/lkm/${kmi}_encore_fas.ko"
	unzip -o "$ZIPFILE" "lkm/*" -d "$TMPDIR" >&2
	[ -f "$lkm_tmp" ] && {
		verify_extracted "$lkm_tmp" "$lkm_tmp".sha256
		cp "$lkm_tmp" "$MODPATH/encore_fas.ko"
		set_perm "$MODPATH/encore_fas.ko" 0 0 0644
	}

	rm -rf "$TMPDIR/lkm"
	if [ -f "$MODPATH/encore_fas.ko" ]; then
		ui_print "- Installed FAS LKM for $kmi"
	else
		ui_print "! No appropiate FAS LKM for $(uname -r), skipping"
	fi
}

# Check Android version
[ "$API" -lt 29 ] && abort_android_version

# Flashable integrity checkup
ui_print "- Extracting verify.sh"
unzip -o "$ZIPFILE" 'verify.sh' -d "$TMPDIR" >&2
[ ! -f "$TMPDIR/verify.sh" ] && abort_corrupted
source "$TMPDIR/verify.sh"

# Extract module files
ui_print "- Extracting module files"
extract "$ZIPFILE" 'module.prop' "$MODPATH"
extract "$ZIPFILE" 'banner.webp' "$MODPATH"
extract "$ZIPFILE" 'service.sh' "$MODPATH"
extract "$ZIPFILE" 'uninstall.sh' "$MODPATH"
extract "$ZIPFILE" 'action.sh' "$MODPATH"
extract "$ZIPFILE" 'cleanup.sh' "$MODPATH"
extract "$ZIPFILE" 'sepolicy.rule' "$MODPATH"
extract "$ZIPFILE" 'bin/encore_profiler' "$MODPATH"
cp "$MODPATH/module.prop" "$MODPATH/module.prop.orig"

# Target architecture
case $ARCH in
"arm64") ARCH_TMP="arm64-v8a" ;;
"arm") ARCH_TMP="armeabi-v7a" ;;
*) abort_unsupported_arch ;;
esac

# Extract executables
extract "$ZIPFILE" "libs/$ARCH_TMP/encored" "$TMPDIR"
cp "$TMPDIR"/libs/"$ARCH_TMP"/* "$MODPATH/bin"
rm -rf "$TMPDIR/libs"

# Extract FAS kernel module
rmmod encore_fas
[ ! -f "/dev/encore_fas" ] && install_fas_lkm

# Extract webroot
ui_print "- Extracting webroot"
unzip -o "$ZIPFILE" "webroot/*" -d "$MODPATH" -x "*.sha256" >&2

# Mitigate root detection for old versions, DO NOT REMOVE!
[ -d /data/encore ] && rm -rf /data/encore
[ -f /data/local/tmp/encore_logo.png ] && rm -f /data/local/tmp/encore_logo.png

if [ "$KSU" = "true" ] || [ "$APATCH" = "true" ]; then
    # They both have webui, only magisk lack webui
	rm "$MODPATH/action.sh"

	# cleanup old symlink on $PATH
	manager_paths="/data/adb/ap/bin /data/adb/ksu/bin"
	for dir in $manager_paths; do
		[ -d "$dir" ] && {
			[ -f "$dir/encored" ] && rm "$dir/encored"
			[ -f "$dir/encore_profiler" ] && rm "$dir/encore_profiler"
			[ -f "$dir/encore_utility" ] && rm "$dir/encore_utility"
		}
	done
fi

extract "$ZIPFILE" "zygisk/$ARCH_TMP.so" "$MODPATH"
unzip -o "$ZIPFILE" "classes*.dex" "packages/*" -d "$MODPATH" -x "*.sha256" >&2

# Set configs
ui_print "- Encore Tweaks configuration setup"
make_dir "$MODULE_CONFIG"
unzip -o "$ZIPFILE" "config/*" -d "$MODULE_CONFIG" -x "*.sha256" >&2
mv "$MODULE_CONFIG/config/"* "$MODULE_CONFIG/"
rm -rf "$MODULE_CONFIG/config"

# Permission settings
ui_print "- Permission setup"
set_perm_recursive "$MODPATH/bin" 0 0 0755 0755
set_perm_recursive "$MODPATH/zygisk" 0 0 0755 0644
set_perm_recursive "$MODPATH/packages" 0 0 0755 0644
for dex in "$MODPATH"/classes*.dex; do set_perm "$dex" 0 0 0644; done

# Gamelist setup
if [ ! -f "$MODULE_CONFIG/gamelist.json" ]; then
  ui_print "- Initializing Gamelist JSON..."
  generate_gamelist
else
  "$MODPATH/bin/encored" check_gamelist
  [ $? -gt 0 ] && {
    ui_print "! Gamelist JSON is malformed, regenerating..."
    generate_gamelist
  }
fi

# SOC CODE:
# 1 = MediaTek
# 2 = Qualcomm Snapdragon
# 3 = Exynos
# 4 = Unisoc
# 5 = Google Tensor
# 6 = Nvidia Tegra
# 7 = Kirin

# Recognize Chipset
soc_recognition_extra
[ $SOC -eq 0 ] && recognize_soc "$(</proc/device-tree/model)"
[ $SOC -eq 0 ] && recognize_soc "$(get_soc_getprop)"
[ $SOC -eq 0 ] && recognize_soc "$(grep -E "Hardware|Processor" /proc/cpuinfo | uniq | cut -d ':' -f 2 | sed 's/^[ \t]*//')"
[ $SOC -eq 0 ] && recognize_soc "$(grep "model\sname" /proc/cpuinfo | uniq | cut -d ':' -f 2 | sed 's/^[ \t]*//')"
[ $SOC -eq 0 ] && {
	ui_print "! Unknown SoC, skipping some tweaks"
	ui_print "! If you think this is wrong, please report to maintainer"
}

echo $SOC >"$MODULE_CONFIG/soc_recognition"

# Easter Egg
case "$((RANDOM % 9 + 1))" in
1) ui_print "- Wooly's Fairy Tale" ;;
2) ui_print "- Sheep-counting Lullaby" ;;
3) ui_print "- Fog? The Black Shores!" ;;
4) ui_print "- Adventure? Let's go!" ;;
5) ui_print "- Hero Takes the Stage!" ;;
6) ui_print "- Woolies Save the World!" ;;
7) ui_print "- How much people will let you live for Encore?" ;;
8) ui_print "- Wen Donate?" ;;
9) ui_print "- Welcome to Encore Tweaks!" ;;
esac
