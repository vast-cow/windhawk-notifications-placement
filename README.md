# Windhawk Notification Placement with Mouse Avoidance

This Windhawk mod lets you choose the monitor and corner for Windows toast notifications. If the cursor is on the same monitor and the notification occupies the corner closest to the cursor, the mod moves it to the farther of the two adjacent corners.

## Install

Requires Windhawk on x86-64 Windows 10 or Windows 11.

1. Open Windhawk and select **Create a New Mod**.
2. Replace the contents of `mod.wh.cpp` with [this fork’s source](notifications-placement.wh.cpp).
3. Select **Compile Mod**, then **Exit Editing Mode**. See the [Windhawk editing guide](https://github.com/ramensoftware/windhawk/wiki/Editing-mode-guidelines).

## Configure

In the mod’s **Settings** tab, choose a monitor and set the horizontal and vertical placement. Set **Monitor** to `0` to use the monitor under the cursor. Choosing **Center** on either axis disables mouse avoidance. The mod’s **Details** tab documents how to select a monitor by its interface name.

- **Click through** sends clicks to the app behind a notification and disables notification buttons and dragging. It is off by default.
- **Notification transparency (%)** applies to the entire notification, including its background, text, images, and buttons. Use 0 for normal appearance (the default) or 100 to hide it completely. A fully transparent notification still receives clicks if **Click through** is off.

Saving either setting updates notifications already on screen. Turn **Click through** off and set transparency to 0 to restore normal interaction and appearance, or disable the mod to restore Windows defaults.

## Credits and license

This fork adds mouse avoidance to m417z’s **Customize Windows notifications placement** mod. See the [original source in `ramensoftware/windhawk-mods`](https://github.com/ramensoftware/windhawk-mods/blob/main/mods/notifications-placement.wh.cpp). The mod source is licensed under the GNU General Public License v3.0.
