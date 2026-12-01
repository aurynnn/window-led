#!/bin/bash
# Quick local build without cmake: builds + installs to ~/.local/lib/qt6/plugins
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
MOC=/usr/lib/qt6/moc
PKGS="Qt6Core Qt6Gui Qt6Widgets Qt6Qml Qt6Quick Qt6DBus"
INC="-DKPLUGINFACTORY_PLUGIN_CLASS_INTERNAL_NAME=ledborder_factory -I. -I/usr/include/kwin $(pkg-config --cflags $PKGS) -I/usr/include/KF6/KConfigCore -I/usr/include/KF6/KConfig -I/usr/include/KF6/KCoreAddons -I/usr/include/KF6/KConfigGui -I/usr/include/KF6/KCMUtils -I/usr/include/KF6/KCMUtilsCore"
LIBS="$(pkg-config --libs $PKGS) -lKF6ConfigCore -lKF6CoreAddons"

# effect
$MOC $INC ledborder.h -o build/moc_ledborder.cpp
$MOC $INC main.cpp -o build/main.moc
g++ -std=c++23 -O2 -fPIC -shared $INC -Ibuild ledborder.cpp main.cpp build/moc_ledborder.cpp \
    -o build/ledborder.so -lkwin $LIBS -lEGL -lGL

# settings page
$MOC $INC ledborder_config.cpp -o build/ledborder_config.moc
g++ -std=c++23 -O2 -fPIC -shared $INC -Ibuild ledborder_config.cpp \
    -o build/kwin_ledborder_config.so $LIBS -lKF6KCMUtils

DEST="$HOME/.local/lib/qt6/plugins/kwin/effects"
install -Dm644 build/ledborder.so "$DEST/plugins/ledborder.so"
install -Dm644 build/kwin_ledborder_config.so "$DEST/configs/kwin_ledborder_config.so"
echo "installed -> $DEST/{plugins,configs}"
