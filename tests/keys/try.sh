# What Electron needs to draw in here. For now.
t() { local n=$1; shift; begin "$n" 8 "$@"; shot "$n-8"; sleep 8; shot "$n-16"; swaymsg -t get_tree > "$out/$n.json"; finish; }
rm -rf "$HOME/.config/Code - OSS"
t code-a code --disable-gpu --ozone-platform=wayland --disable-workspace-trust ~/work
t code-b code --disable-gpu --ozone-platform=wayland --disable-workspace-trust --skip-welcome ~/work
mkdir -p "$HOME/.config/Code - OSS/User"; echo '{"workbench.startupEditor": "none", "window.titleBarStyle": "custom"}' > "$HOME/.config/Code - OSS/User/settings.json"
t code-c code --disable-gpu --ozone-platform=wayland --disable-workspace-trust ~/work
echo '{"workbench.startupEditor": "none", "chat.disableAIFeatures": true}' > "$HOME/.config/Code - OSS/User/settings.json"
t code-d code --disable-gpu --ozone-platform=wayland --disable-workspace-trust ~/work
cp -r /usr/lib/code/product.json "$out/" 2>/dev/null
f=com.vscodium.codium
t codium-a flatpak run $f --ozone-platform=wayland --disable-workspace-trust ~/work
t codium-b flatpak run $f --no-sandbox --ozone-platform=wayland --disable-workspace-trust ~/work
t codium-c flatpak run --env=ZYPAK_DISABLE_SANDBOX=1 $f --no-sandbox --disable-gpu --in-process-gpu --ozone-platform=wayland ~/work
t codium-d flatpak run --socket=x11 --nosocket=wayland $f --no-sandbox --disable-gpu ~/work
t obs-a flatpak run md.obsidian.Obsidian --ozone-platform=wayland
t obs-b flatpak run --socket=x11 --nosocket=wayland md.obsidian.Obsidian --no-sandbox --disable-gpu
