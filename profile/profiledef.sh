#!/usr/bin/env bash
# shellcheck disable=SC2034
iso_name="dynos-@VARIANT@"
iso_label="DYNOS_$(date --date="@${SOURCE_DATE_EPOCH:-$(date +%s)}" +%Y%m)"
iso_publisher="dynOS"
iso_application="dynOS live and installer for Macs with the T2 chip"
iso_version="$(date --date="@${SOURCE_DATE_EPOCH:-$(date +%s)}" +%Y.%m.%d)"
install_dir="arch"
buildmodes=('iso')
bootmodes=('uefi.grub')
pacman_conf="pacman.conf"
airootfs_image_type="squashfs"
airootfs_image_tool_options=('-comp' 'zstd' '-Xcompression-level' '15' '-b' '1M')
# archiso drops the execute permission while copying, so it has to be listed here.
file_permissions=(
  ["/etc/shadow"]="0:0:400"
  ["/etc/gshadow"]="0:0:400"
  ["/etc/sudoers.d"]="0:0:750"
  ["/etc/sudoers.d/99-dynos-live"]="0:0:440"
  ["/etc/sudoers.d/20-dynos-iphone"]="0:0:440"
  ["/usr/local/bin/dynos-session"]="0:0:755"
  ["/usr/local/bin/dynos-app"]="0:0:755"
  ["/usr/local/bin/xdg-open"]="0:0:755"
  ["/usr/local/bin/dynos-check"]="0:0:755"
  ["/usr/local/bin/dynos-stable"]="0:0:755"
  ["/usr/local/bin/dynos-update"]="0:0:755"
  ["/usr/local/bin/dynos-firewall"]="0:0:755"
  ["/usr/local/bin/dynos-place"]="0:0:755"
  ["/usr/local/bin/dynos-quickshare"]="0:0:755"
  ["/usr/local/bin/dynos-share"]="0:0:755"
  ["/usr/local/bin/dynos-render"]="0:0:755"
  ["/usr/local/lib/dynos/"]="0:0:755"
  ["/usr/lib/systemd/system-sleep/"]="0:0:755"
  ["/usr/share/dynos/dynoshell/scripts/"]="0:0:755"
  ["/usr/share/dynos/dynoshell/plugins/"]="0:0:755"
)
