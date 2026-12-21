# Windhawk Notification Placement with Mouse Avoidance

This Windhawk mod lets you choose the monitor and corner for Windows toast notifications. While notifications are displayed, the mod checks how close the cursor is to each notification body on the same monitor. It moves the whole stack to the adjacent corner with the most clearance, favoring a horizontal move if both corners offer the same clearance. The window keeps its new corner for subsequent notifications until a placement setting changes.

## Install

Requires Windhawk on x86-64 Windows 10 or Windows 11.

1. Open Windhawk and select **Create a New Mod**.
2. Replace the contents of `mod.wh.cpp` with [this fork’s source](notifications-placement.wh.cpp).
3. Select **Compile Mod**, then **Exit Editing Mode**. See the [Windhawk editing guide](https://github.com/ramensoftware/windhawk/wiki/Editing-mode-guidelines).

## Configure

In the mod’s **Settings** tab, choose a monitor and set the horizontal and vertical placement. Set **Monitor** to `0` to use the monitor under the cursor. Choosing **Center** on either axis disables mouse avoidance. The mod’s **Details** tab documents how to select a monitor by its interface name.

| Setting | Default | Behavior |
| --- | ---: | --- |
| **Mouse avoidance distance (DIP)** | 300 | Distance from the notification body. At 150% scaling, 300 DIP is 450 pixels. Values of 0 or less require overlap with the body. |
| **Mouse polling interval (ms)** | 100 | Time between checks while notifications are displayed. Values of 0 or less use 100 ms. |

Both mouse settings apply when saved. The first check runs as the first notification appears, and monitoring stops when the last notification begins to disappear.

## Credits and license

This fork adds mouse avoidance to m417z’s **Customize Windows notifications placement** mod. See the [original source in `ramensoftware/windhawk-mods`](https://github.com/ramensoftware/windhawk-mods/blob/main/mods/notifications-placement.wh.cpp). The mod source is licensed under the GNU General Public License v3.0.
