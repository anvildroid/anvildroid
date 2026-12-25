# AnvilDroid user guide

How to use AnvilDroid day to day: set up Android, manage devices, run apps,
map game controls and adjust the app. For installation see the
[README](../README.md#install); for internals see the
[technical guide](TECHNICAL.md).

The sidebar has four pages: **Apps**, **Devices**, **Game Controls** and
**Settings**. A *device* is one isolated Android system (a Waydroid runtime)
with its own apps, data and settings. You can run several side by side.

- [First start](#first-start)
- [Apps](#apps)
- [Devices](#devices)
- [Android images](#android-images)
- [Device settings](#device-settings)
- [Game controls](#game-controls)
- [Developer (ADB)](#developer-adb)
- [Settings: themes, updates, startup](#settings)
- [Troubleshooting](#troubleshooting)

## First start

![Get started guide on the Apps page](images/quick-start.png)

When no device exists yet, the **Apps** page shows **Get started** with three
steps:

1. **Get Android** downloads and verifies the official Android 13 image
   (about 1 GB, no Google apps). If the Waydroid tools are missing, this step
   offers **Open setup** instead, which installs them.
2. **Create and start** makes a device called "My Android" and boots it. The
   first start takes a few minutes while the image is prepared.
3. **Install APK** becomes available once the device is running.

You can keep using the app while a step runs. If you already use Waydroid,
AnvilDroid shows it as **System Waydroid** and skips this guide.

## Apps

![App library with apps from a running device](images/apps.png)

- **Open an app:** click it. Each Android app opens in its own desktop window.
  The **Waydroid** tile opens the full Android UI of that device instead.
- **Install an APK:** **Install APK**, choose the file, then pick one or more
  running devices to install it on.
- **Device chips** above the grid show every device with its state and app
  count. A stopped device has a **Start** button right there.
- **Find apps:** search with <kbd>Ctrl</kbd>+<kbd>K</kbd>, filter by device or
  tag, or turn on **Favorites only**. Click the heart on a tile to favorite it.
  The **+** button next to the tag filter creates and manages tags.
- **Grid or list:** switch with the two buttons on the right of the filter bar.
  When apps from several devices are shown, they are grouped per device.
- **Right-click an app** for more: App details, Android App Info,
  Compatibility… (per-app *Fake Wi-Fi* and *Mouse as touch*), Force-stop…,
  Create/update menu shortcut, Uninstall….

![Play Store, Clock, Music and Calendar open in their own windows](images/app-windows.jpg)

Only apps from running devices are listed. New apps get a menu shortcut in your
desktop's application menu automatically (you can turn this off in Settings).

## Devices

![Devices page with live usage](images/devices.png)

**Devices** has three tabs: **Devices**, **Android images** and
**Developer (ADB)**.

- **Create a device:** open **+ New device**, enter a name, choose an image and
  click **Create device**. You need an image first; see
  [Android images](#android-images). **Device identity** sets the model apps
  see from the first boot: **Automatic** picks a Google Pixel that shipped with
  the image's Android version (custom images keep their own identity).
- **Row actions:** Start / Stop, Restart, **Open Waydroid** (full Android UI)
  and **Settings**. Tick several rows to start, stop or restart them together.
- **Quick switches:** the two menus under each name change the device identity
  (e.g. Pixel 8 Pro) and the GPU. A running device restarts to apply them.
- **Usage** shows memory, CPU, disk and GPU while a device runs.
- The **Default** tag marks the device that opens when nothing else is chosen.
  Change it in the device's settings (**Set as default**).
- **Troubleshoot** shows setup checks and **Restart controller**.

## Android images

The **Android images** tab lists the images you can create devices from.

- **Official images:** download the Waydroid VANILLA image (no Google apps) or
  GAPPS (with Google Play). Downloads are verified before use.
- **Community images:** newer Android versions built by WayDroid-ATV
  (LineageOS 23.2 / Android 16 and LineageOS 24.0 / Android 17), with or
  without Google apps. They are not published by Waydroid. AnvilDroid reads
  the list of builds it was tested with from its GitHub repository when you
  check for images, and verifies each download against the checksum in that
  list. The link button on a row shows its system and vendor download links; click one to copy it.
  An image marked **Update required** needs a newer AnvilDroid; update
  the app in **About** first.
- **Import custom image…:** use your own `system.img` and `vendor.img` from a
  folder, a ZIP file or a URL. When a release publishes the two separately,
  tick **System and vendor are separate downloads** and paste both URLs; each
  can be a ZIP holding that image or the raw `.img`. ext4, EROFS and SquashFS
  images work; custom images are experimental.
- **Create device** starts a new device from an image. **Reinstall** replaces
  the Android system of a stopped device; it erases that device's apps and data.

## Device settings

![Device settings with categories](images/device-settings.png)

Open a device's **Settings** from the Devices page. Pick a category on the
left; **Simple** shows the common ones, **Advanced** adds storage, display
backend, diagnostics and exact RAM/CPU limits. The buttons on top set the
default device, rename, reinstall or delete it (stop it before deleting).

| Category | What it does |
|---|---|
| Graphics | Choose the GPU, or Automatic. Saving restarts Android. |
| Display | Desktop windows (one window per app) or the full Android UI. Only one mode at a time. |
| Performance | RAM and CPU limits, with presets from Light to Unlimited. |
| Notifications | Show Android notifications on the desktop; turn them off per app. |
| Camera | Pass one or more of this computer's cameras to Android. |
| Device identity | Spoof the Android device model (Pixel, Galaxy, ROG Phone…). Some apps behave differently per model. |
| Google Play | Help with Play Protect registration on GAPPS images. |
| ARM translation | Install libndk_translation, libhoudini or Teto to run ARM-only apps. Teto is open source, for Android 13 devices, and runs 64-bit ARM apps only. |
| Storage (Advanced) | Where the device's data lives, moving it to another disk, and **Shared folders** from your home that appear under `/sdcard/AnvilDroid`. |
| Managed copy (Advanced) | Import System Waydroid's apps and data into a separate device. |
| Diagnostics (Advanced) | Session details and **Export report** (a JSON file for bug reports). |

Settings marked to apply on restart take effect the next time the device
starts.

## Game controls

![Game Controls with control schemes](images/game-controls.png)

Play touch games with your keyboard and mouse. Controls are set up once per
game and device.

1. **Open the editor.** Right-click the game on the **Apps** page and choose
   **Edit controls**, or click **Edit controls** next to it on the **Game
   Controls** page. AnvilDroid opens the game if it is not open yet and shows
   the editor on top of it. Pressing <kbd>F2</kbd> in the game window does the
   same. An already open game is not brought to the front: switch to its
   window yourself.
2. **Place controls and press keys.** Pick a control from the palette, click
   the on-screen button it should press, then press the key (or mouse button)
   for it. The palette starts with **Tap**, **Joystick (WASD)**, **Aim with
   mouse**, **Shoot (left mouse)** and **Skill**; the others are under
   **More**. Double-click an empty spot to add a Tap there, or right-click an
   empty spot to pick any control from a small palette and place it right
   there. <kbd>Esc</kbd> cancels the step you are in.
3. **Save.** The controls work whenever that game has focus. Leaving the
   editor with unsaved changes asks you to confirm.

| Key (in the game window) | Action |
|---|---|
| <kbd>F2</kbd> | Edit controls |
| <kbd>F3</kbd> | Turn the controls on or off (e.g. to type in chat) |
| <kbd>F4</kbd> | Show or hide the key hints |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Q</kbd> | Switch to the game's next scheme while playing |
| <kbd>Esc</kbd> | Cancel the current step in the editor |

**Settings of a control.** Click the gear beside the selected control, or
right-click the control, to open its settings next to it. The popup shows the
few settings that matter most for that kind of control (for a Tap: **Key**,
**Type** and **Duration**); **More...** lists the rest and **Copy this
control**. Arrows step a value; click a number to type it, then
<kbd>Enter</kbd>.

**Labels.** Give a control a name of your own, such as "Jump" or "Reload":
open its settings, choose **More...**, click **Label**, type up to 12
characters (English letters, digits and punctuation) and press
<kbd>Enter</kbd>. <kbd>Esc</kbd> keeps the old label; an empty label removes
it. The label is shown under the key on the control, in the editor and while
you play, in place of "Tap" or "Hold". A label that is too long for the ring
is cut short with "..".

**Key hints.** The markers shown over the game while you play can be made
fainter: in the editor choose **Help**, then use **-** and **+** beside **Key
hints while playing** (10% to 100%; the sample next to it shows the result).
The setting belongs to the scheme and is stored when you **Save**.
<kbd>F4</kbd> still hides the hints completely. Messages such as "Controls:
Default" always stay fully visible.

Controls you can place: Tap, Hold, Joystick, Swipe, Repeat tap, Skill, Macro,
Aim point, Mouse touch, Mouse camera, Right-click move and Zoom.
[Game controls](GAME-CONTROLS.md) describes each one.

**Zoom with the mouse wheel.** For games and maps that zoom with two fingers,
add **Zoom** (under **More controls...**), one per game. Scrolling up moves
two fingers apart (zoom in), scrolling down moves them together (zoom out);
keep scrolling to keep zooming. When the fingers cannot go any further they
stay where they are while you keep scrolling, and let go a moment after the
wheel comes to rest. Open the control's settings to change:

- **Zoom with** - **Scroll**, or **Ctrl + scroll** when the game also needs
  the plain wheel (for example to scroll lists).
- **Centre** - **mouse pointer** zooms where you point; **this spot** always
  zooms around the place you dragged the control to.
- **Zoom speed** - how far one wheel step zooms, 10% to 1000%.

The **Game Controls** page lists every game with saved controls, per device,
with its keys ("Space · Hold", "W A S D · Joystick"). A device has to be
running for its games to appear and for **Edit controls** to work. Open
**Schemes** under a game to keep several layouts:

- The **Active** badge names the scheme the game uses; the editor saves to it.
- **Use** makes the selected scheme active.
- **New**, **Clone** and **Rename** take the name typed in **New name**.
- **Export** saves a scheme as an AnvilDroid JSON file; **Import…** loads one.
- New, cloned and imported schemes are **not** active until you choose **Use
  now** (shown right after adding one) or select them and press **Use**.
- **Reset…** clears every control in the selected scheme and **Remove…**
  deletes a custom scheme that is not active (Default cannot be removed).
  Both ask first.

**Switching schemes in the game.** While you play, press
<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Q</kbd> to change to the game's next
scheme, in the order of the list and back to the first after the last. The
window shows "Controls: " and the scheme's name, and the new controls work at
once; the game is not restarted. Keys held at that moment are released. With
only one scheme the window says so. The shortcut is not passed on to the
game. It is left to the game when the current scheme has no controls, or has
a control on <kbd>Ctrl</kbd> or <kbd>Shift</kbd> (so holding crouch and sprint
and pressing <kbd>Q</kbd> never switches schemes); change the scheme in
AnvilDroid then.

In the editor, the title **Editing: _scheme_** at the top left opens the list
of the game's schemes; pick one to edit it instead. If you have unsaved
changes you are asked to **Save** them, **Discard** them or **Stay**. The
scheme you pick also becomes the active one. Schemes are added, renamed and
removed on the **Game Controls** page.

Save or cancel the editor in the game window before changing schemes on the
**Game Controls** page or with the shortcut.

**Mouse as touch.** Some apps only react to a finger, not to a mouse click.
Right-click the app on the **Apps** page and choose **Mouse as touch**; a
check mark shows that it is on. The left mouse button then acts as a finger in
that app. Stop and reopen the app for the change to take effect.
**Touch diagnostics** installs a small probe app to check that touches arrive.

## Developer (ADB)

The **Developer (ADB)** tab connects a running device to ADB so Android Studio
can see it. Click **Connect** for a device, then select it in Android Studio and
approve USB debugging in Android if asked. Under **Android SDK** you can point
to the same `adb` that Android Studio uses. Connections stay on this computer
and end when the device or controller stops.

## Settings

![Appearance settings with themes and accent colours](images/appearance.png)

- **Theme:** **HUD** (square, high-contrast game look; the default) or
  **Classic** (rounded, calm). Both have the same pages and controls.
- **Light or dark:** System follows your desktop, or pick one.
- **Accent colour:** Blue, Forge, Toxic, Crimson, Synthwave or Ice.
- **Updates:** **Check for updates** downloads the right package for your
  system after you confirm, then restarts AnvilDroid. If you installed from the
  package repository, normal system updates work too.
- **Minimize to panel, Auto startup, Startup minimize** and automatic menu
  shortcuts for new apps.
- **Start at login:** choose which devices start when you log in.

![The Classic theme in light mode](images/theme-classic.png)

## Troubleshooting

- **A device does not start:** open **Devices → Troubleshoot** to see what is
  missing; **Restart controller** if the service looks stuck.
- **An app misbehaves:** right-click it → **Force-stop…** and open it again.
  Apps that need Wi-Fi or treat the mouse oddly can be adjusted under
  **Compatibility…**.
- **Report a bug:** device **Settings → Diagnostics → Export report**
  (Advanced view) and attach the file to a
  [GitHub issue](https://github.com/anvildroid/anvildroid/issues).
- More on limits (Play Integrity, NVIDIA, image support):
  [compatibility and limitations](TECHNICAL.md#compatibility-and-limitations).
