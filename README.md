# window-led: LED Window Borders for KWin

![Focused window with an animated rainbow glow; the window behind it has a soft still outline](screenshot.png)

Animated, glowing "LED strip" borders for KDE Plasma 6 (KWin, Wayland), so you can
tell windows apart at a glance.

- **Focused window:** a ring of light with two bright "comets" chasing around it,
  plus a soft outer glow. Rainbow or any two colours.
- **Other windows:** a still, dim outline and glow.
- Switching focus cross-fades smoothly.
- Settings page with presets: *Calm rainbow, Rainbow party, LED strip, Neon
  cyberpunk, Ice, Fire, Matrix, Minimal (no motion)*. You can also set everything by hand.

Tested on Plasma / KWin 6.8. The plugin is built for one exact KWin version, so
**rebuild it after every KWin update** (see the auto-rebuild section below).

## Install (system-wide, recommended)

Build dependencies:

| distro | command |
|---|---|
| Arch / CachyOS / Manjaro | `sudo pacman -S --needed cmake extra-cmake-modules vulkan-headers` |
| Fedora | `sudo dnf install cmake extra-cmake-modules kwin-devel kf6-kcmutils-devel vulkan-headers` |
| Debian / Ubuntu | `sudo apt install cmake extra-cmake-modules kwin-dev libkf6kcmutils-dev libvulkan-dev` |

Vulkan headers are needed because KWin's own CMake package asks for them. This
effect doesn't use Vulkan.

```sh
git clone https://github.com/aurynnn/window-led.git
cd window-led
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

Then log out and back in. Turn it on in **System Settings → Window Management →
Desktop Effects → LED Window Borders**. Click ⚙ next to it for settings and presets.

## Install (per user, no root, no cmake)

```sh
./build.sh        # installs into ~/.local/lib/qt6/plugins
mkdir -p ~/.config/plasma-workspace/env
echo 'export QT_PLUGIN_PATH="$HOME/.local/lib/qt6/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"' \
  > ~/.config/plasma-workspace/env/ledborder.sh
```

Log out and back in, then turn it on as described above.

## Auto-rebuild after KWin updates (Arch / pacman)

Edit the `Exec =` path in `ledborder.hook` to point at this folder, then run:

```sh
sudo install -Dm644 ledborder.hook /etc/pacman.d/hooks/ledborder.hook
```

After each kwin upgrade, the hook runs `auto-rebuild.sh`. That script rebuilds the
plugin as the user who owns this folder and writes a log to `build/auto-rebuild.log`.
KWin ignores a stale build; it never crashes because of one.

## Settings

The settings are stored in `~/.config/kwinrc` under the `[Effect-ledborder]` group.
To apply changes you made in that file without logging out, run
`qdbus6 org.kde.KWin /Effects reconfigureEffect ledborder`.

| key | default | meaning |
|---|---|---|
| Rainbow | true | false = blend Color1 → Color2 |
| Color1 / Color2 | 0,200,255 / 190,60,255 | colours in two-colour mode |
| Brightness | 0.7 | brightness of the focused ring |
| BorderWidth | 3 | ring thickness (px) |
| ChaseSpeed | 0.12 | comet laps per second (0 = no comets) |
| HueSpeed | 0.03 | colour shift speed |
| LedCount | 0 | >0 splits the ring into separate LED dots |
| GlowSize / GlowStrength | 26 / 0.85 | focused glow |
| InactiveColor | 170,200,255 | other windows |
| InactiveOpacity / InactiveWidth / InactiveGlow | 0.45 / 1 / 0.22 | other windows |
| Radius | 14 | corner radius; match your window decoration |
| ShowOnMaximized | true | |

## Known limits

- The glow can't extend past the window's shadow, so it may end in a hard edge there.
- Colours aren't colour-managed, so HDR outputs may show them slightly off.

## Credits

Made by [aurynnn](https://github.com/aurynnn).

## License

GPL-2.0-or-later. It links against KWin, which uses the same license.
