#!/usr/bin/env bash
# Runs the built application on a virtual screen of an 11-inch iPad and takes pictures.
mkdir -p /tmp/shots
export DISPLAY=:7 FONTCONFIG_FILE=/etc/fonts/fonts.conf HOME=/tmp/home LANG=ru_RU.UTF-8 LANGUAGE=ru LOCALE_ARCHIVE=/usr/lib/locale/locale-archive QT_QPA_PLATFORM=xcb QT_FORCE_STDERR_LOGGING=1 LIBREPAINT_TOUCH_INTERFACE=1
mkdir -p "$HOME"
Xvfb :7 -screen 0 1180x820x24 +extension GLX +render & sleep 2
openbox & sleep 1
picom --backend xrender --config /dev/null > /dev/null 2>&1 & sleep 1
repo=$PWD
# Software OpenGL of the same package set as the application.
export mesa=$(nix build --inputs-from . nixpkgs#mesa^out --no-link --print-out-paths 2>/dev/null); echo "mesa $mesa"
start() { nix develop "$repo#librepaint-linux" --command bash -c '
  export LD_LIBRARY_PATH=/tmp/app/lib:/tmp/app/lib64:$mesa/lib LIBGL_DRIVERS_PATH=$mesa/lib/dri __GLX_VENDOR_LIBRARY_NAME=mesa LIBGL_ALWAYS_SOFTWARE=1 PATH=/tmp/app/bin:$PATH XDG_DATA_DIRS=/tmp/app/share:$XDG_DATA_DIRS
  export KRITA_PLUGIN_PATH=/tmp/app/lib/kritaplugins QT_PLUGIN_PATH=$(ls -d /nix/store/*/lib/qt-6/plugins | paste -sd:)
  exe=/tmp/app/bin/LibrePaint; ls -l "$exe" /tmp/app/lib/kritaplugins | grep -iE "LibrePaint|touchui"; echo "plugins $QT_PLUGIN_PATH"
  exec "$exe" --nosplash $ARGS' > "/tmp/shots/$1.log" 2>&1 &
  app=$!; }
ready() { for i in $(seq 1 60); do sleep 1; kill -0 $app 2>/dev/null || { cat /tmp/shots/*.log; exit 1; }; done; }
stop() { pkill -TERM -x LibrePaint; pkill -TERM -f /tmp/app/bin/LibrePaint; sleep 4; pkill -KILL -f /tmp/app/bin/LibrePaint; sleep 1; }
export ARGS="--new-image RGBA,U8,1600,1100"; start app
shot() { import -window root "/tmp/shots/$1.png"; }
tap() { xdotool mousemove "$1" "$2"; sleep .2; xdotool click 1; sleep 2; }
for i in $(seq 1 60); do sleep 1; kill -0 $app 2>/dev/null || { cat /tmp/shots/app.log; exit 1; }; done; shot 01-start
Y=66
slide() { xdotool mousemove "$1" "$2" mousedown 1; for i in $(seq 1 20); do xdotool mousemove $(($1 + i * ($3 - $1) / 20)) $(($2 + i * ($4 - $2) / 20 + (i % 4) * ${5:-0})); sleep .02; done; }
slide 300 420 600 380 25; xdotool mouseup 1; sleep 2; shot 02-stroke
slide 35 330 35 290; sleep 1; shot 03-size; xdotool mouseup 1; sleep 1
tap 957 $Y; shot 04-brushes
tap 1060 $((Y + 110)); shot 05-brushes-settings
tap 1100 $Y; shot 06-layers
tap 1065 117; shot 06b-layer-added
tap 1135 237; slide 1100 556 1000 556; xdotool mouseup 1; sleep 1; shot 06c-layer-changed
tap 1077 664; shot 06d-layer-menu; xdotool key Escape; sleep 1
tap 1135 237; tap 1010 608; shot 06e-layer-mode; tap 1010 237; shot 06f-other-layer
tap 1145 $Y; shot 07-colour
tap 500 600; shot 08-canvas-closes-panel
tap 215 $Y; shot 09-more
xdotool key Escape; sleep 1; tap 614 $Y; shot 10-fill
tap 614 $Y; shot 11-fill-again
# The options of the tools. The second tap opens them.
options() { tap 500 760; tap "$1" $Y; tap "$1" $Y; shot "11-$2"; }
more() { xdotool mousemove "$1" 500; for i in $(seq 1 15); do xdotool click 5; sleep .05; done; sleep 1; }
options 524 select; options 569 transform; options 659 shapes; options 749 text; options 794 sampler
tap 957 $Y; tap 500 700; tap 316 $Y; shot 12-commands
tap 150 205; shot 12b-first-menu
tap 1100 $((Y + 50)); tap 316 $Y; tap 500 700; tap 316 $Y; tap 150 170; xdotool type "строе"; sleep 1; shot 12c-search
tap 500 700; tap 195 $Y; xdotool key Escape; sleep 1; tap 361 $Y; shot 13-clean
# The quick menu and the gestures of the pen, in the first menu of the list.
tap 35 $Y; tap 316 $Y; tap 150 205; shot 13b-interface-menu
tap 150 295; shot 13c-quick-menu; tap 1100 700
tap 316 $Y; tap 150 205; tap 150 341; shot 13d-pencil; tap 150 170; shot 13e-pencil-options; xdotool key Escape; sleep 1
tap 500 700; tap 361 $Y
# Back to the gallery without saving, then a second picture.
tap 35 $Y; shot 14-controls-again
tap 957 $Y; tap 500 700; tap 75 $Y; shot 15-close-question; xdotool key Tab; sleep .5; shot 15b-dont-save; xdotool key space; sleep 3; shot 16-gallery
xdotool key ctrl+n; sleep 5; shot 17-new; xdotool key Return; sleep 8; shot 18-second-picture
kill -0 $app && echo "still running" || { echo "stopped"; tail -60 /tmp/shots/app.log; exit 1; }

# The selection bar, pinned and released, must not bring back the tab bar.
xdotool key Escape; sleep 1; xdotool key ctrl+a; sleep 2; shot 20-selection
xdotool key ctrl+shift+a; sleep 1
tap 1010 $Y; sleep 2; stop
# A start with the smudge preset of the last session and a picture that was not saved.
rc=$(find / -xdev -type f -user "$(id -un)" \( -iname "*paint*rc" -o -iname "*krita*rc" \) -not -path "/proc/*" -not -path "$repo/*" 2>/dev/null); { echo "$rc"; grep -nE "LastPreset|lastBrush" $rc /dev/null; } > /tmp/shots/home.txt
for f in $rc; do sed -i -E "s/^(LastPreset_[^=]*)=.*/\1=k) Blender Basic/; /lastBrush/d" "$f"; done; grep -nE "LastPreset|lastBrush" $rc /dev/null >> /tmp/shots/home.txt
printf 'no picture' > "$HOME/.librepaint-565-document_0-autosave.kra"
export ARGS=""; start second; ready; shot 21-recovery
xdotool key Escape; sleep 3; shot 22-gallery; tap 1110 50; shot 22b-gallery-more; xdotool key Escape; sleep 1
rm -f "$HOME"/.librepaint-*-autosave.kra
xdotool key ctrl+n; sleep 5; shot 23-new; xdotool key Return; sleep 8; shot 24-smudge-after-restart
tap 957 $Y; shot 25-brush-after-restart; tap 1010 $Y; shot 26-smudge; tap 957 $Y; shot 27-brush-again
tap 1060 $Y; shot 28-eraser; tap 957 $Y; shot 29-brush-after-eraser
xdotool key ctrl+a; sleep 2; shot 30-selection
tap 614 $Y; tap 614 $Y; shot 31-fill-options
more 640; shot 32-fill-options-end
tap 500 760; tap 524 $Y; tap 524 $Y; tap 660 340; shot 33-select-more
kill -0 $app && echo "second start still running" || { tail -60 /tmp/shots/second.log; exit 1; }
