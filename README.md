# EdgeMonitor

Grab a window by its title bar and drag it through the top edge of your center monitor. Keep holding, pull it back through the bottom edge, and release it on your home desktop. Your left and right monitors keep their own desktops.

**[Download for Windows 11 x64](docs/downloads/EdgeMonitor-Windows-x64.zip?raw=1)** · [Explore the interactive desk](https://zudax09.github.io/EdgeMonitor/) · [What's new in 0.1.8](RELEASE.md) · [Build from source](BUILD.md)

[![Three-monitor desk. The pointer drags a field note up to the purple virtual page and straight back down onto the center monitor, holding the title bar both ways.](media/three-monitor-desk.gif)](https://zudax09.github.io/EdgeMonitor/)

Watch the center monitor and the purple **Notes** page. On the first trip the pointer carries the note both ways. On the second it lets go on Notes, comes home empty-handed, then goes back for the note. Solid frames are physical monitors. Dashed frames are virtual pages. [Pause or step through the desk](https://zudax09.github.io/EdgeMonitor/) · [Watch the three-monitor video](https://zudax09.github.io/EdgeMonitor/assets/three-monitor-desk.mp4)

## Updating EdgeMonitor

Choose **Exit EdgeMonitor** in the tray, extract the whole ZIP into a fresh folder, and run **EdgeMonitor.exe** there. The new copy reuses your existing virtual displays and saved assignments. If you made a startup shortcut, update it to point to the new executable.

## Set up your desk

To open a page by pushing past the **top of your center monitor**, first enable the virtual displays in Windows, then assign one to that edge in EdgeMonitor. The virtual display can sit off to the side in Windows and still open above the center monitor when you use the gesture.

### 1. Identify your monitors in Windows

1. Extract the entire ZIP to a folder you want to keep and run **EdgeMonitor.exe**. On first launch, approve the bundled virtual display driver setup. EdgeMonitor supports one to three physical monitors and adds three virtual displays on a fresh setup.
2. Open **Windows Settings → System → Display** and click **Identify**. A number appears on each physical screen. Note which one is your center monitor. Keep a physical monitor as your main display, and keep the physical screens arranged as they sit on your desk.
3. Select each virtual display in the diagram. Choose **Extend desktop to this display** if it is disconnected, then apply the change.

> **Where to put virtual displays.** You can keep your current layout. EdgeMonitor uses the gesture assignments below and protects shared edges while it controls the pointer. Windows can still carry the pointer onto an adjacent virtual display when EdgeMonitor is closed or an administrator window takes control. To reduce accidental crossings in those situations, move **only the virtual displays** into a diagonal staircase off an outside corner, as shown below. Keep as little shared edge as Windows allows, then click **Apply**.

![Example display layout. Physical monitors 1 and 2 are landscape, with portrait monitor 3 on their right. Virtual displays 5, 4 and 6 step diagonally up and right from the corner of monitor 3.](media/display-layout.svg)

In this example, **2** is the center monitor. The display numbers on your PC may differ.

### 2. Assign a virtual page above the center monitor

Your first push through a free edge can assign an available display automatically. To choose exactly which virtual display opens, use the tray menu.

1. Click the **EdgeMonitor icon** in the Windows notification area near the clock. If it is hidden, open the tray overflow. You can also press **Ctrl+Alt+M**. If another app owns that shortcut, try **Ctrl+Alt+Shift+M**.
2. Choose **Assign a virtual page to an edge**. Pick a **virtual display** marked **Unassigned**. A page already in use lists its physical monitor and direction.
3. Choose the **physical monitor** you want to switch, then **Above**. On a horizontal desk the menu adds **Left**, **Center**, or **Right** beside the display name, which helps when two monitors are the same model. For example, if your center monitor is Display 2, the path is **Assign a virtual page to an edge → an unassigned display → Display 2 → Above**. That direction now belongs to the selected virtual display.
4. Reopen the tray. Choose **Open on Display 2 → 1 above** to visit the page immediately. Choose **Open on Display 2 → Home** to bring just that monitor back. Each monitor has its own **Open on** row, and a checkmark marks its current page.

**Used by Display …** means another virtual page already occupies that direction. Pick a free direction, or select the other virtual display and choose **Unassign this page**. **Shared edge, open from menu** means a physical neighbor spans that entire edge. You can still open the assigned page through **Open on**. Choose a side with an exposed section if you want to reach it with the mouse.

### 3. Try the gesture

Grab a disposable window by its title bar on the center desktop. Aim for an exposed part of the top edge and **keep moving upward after the pointer reaches the edge**. When the page above opens, keep the button down and move the window into view. Now drag down through that page’s bottom edge. Release the button once the window is back on your center desktop.

To leave a window on the virtual page, release the title bar there first. Bring just the pointer back down through the edge. Next time you push up, the window is still there. Moving across a shared physical border still takes the pointer to the neighboring monitor.

If you change your mind while the page is opening, move back into the desktop or cross onto another monitor. EdgeMonitor cancels the pending switch. Once the page is visible, moving through an exposed part of the opposite edge brings you home.

### 4. Get home when another monitor is in the way

Follow the **Home** arrow and push through the highlighted strip. The guide disappears after about two seconds. The gesture keeps working, including while you hold a window by its title bar. Only that monitor comes home.

- **Portrait screen on the right.** If the page is to its right, push left through a highlighted section. A taller screen centered beside a shorter one usually has two exposed sections. Line up their tops or bottoms and you may see only one.
- **Three equal screens in a row.** Push right to open a page beyond the right screen. To come home, push right again through the middle half of that same outside edge. On the left screen, push left twice. The ends of the edge remain available for more pages.
- **Both sides shared.** If you opened a side page on the middle screen from the tray, look for the Home strip on the top or bottom. EdgeMonitor picks an exposed section you can reach. You can also choose **Open on** for that monitor, then **Home**.

During a title-bar drag, EdgeMonitor leaves room for the window where it could otherwise spill onto another physical monitor. You can pull back as soon as the window reaches the return edge. Let go to use the full page again. Oversized windows and apps with custom drag controls may still overlap another screen.

## Pointer alignment

This step is optional. If the pointer seems to jump across a border, the screens may be drawing the same number of pixels at different physical sizes. Calibration changes where EdgeMonitor lands the pointer and where it marks **Home**. Windows display settings stay the same.

1. Open **Align pointer between monitors** in the tray. Pick two displays by their Windows numbers. The arrow indicates a side-by-side or stacked pair. EdgeMonitor brings the desktops home and shows guides on the two screens.
2. Drag the mint **1** marks until they form one straight line across the gap. Repeat with the purple **2** marks. Keep the pairs well apart for accuracy. You can also press **Tab** to select a mark and use the arrow keys to move it one pixel.
3. Move the mouse along the edge. A white line previews the crossing. Choose **Save alignment** on either screen, or press **Esc** to discard edits.
4. Test near both ends. To remove a correction, pick the checked pair again and choose **Use Windows layout**. Pausing EdgeMonitor temporarily restores normal Windows travel.

Each pair is saved for its relative position, orientation and resolution. If one side meets two neighbors, calibrate each pair separately. The Windows junction separates their ranges. A pair needs a shared edge and space for marks at least 48 pixels apart on each side. Screens separated by a gap or touching only at a corner have no crossing to adjust.

Calibration applies to relative mouse movement while EdgeMonitor controls the pointer. It cannot change how Windows draws a cursor spanning two screens, align window contents across the seam, or override an app that takes control of the pointer.

## Tray menu guide

Click the EdgeMonitor icon beside the clock or press **Ctrl+Alt+M**. To visit a page, use **Open on**. To change where a gesture leads, use **Assign**.

| In the tray | What it does |
| --- | --- |
| **Bring all monitors home** | Show the original desktop on every panel. Windows left on virtual pages stay there. |
| **Pause switching and go home** / **Resume edge switching** | Bring every monitor home and suspend gestures until you resume. The tray tooltip shows when switching is paused. |
| **Open on Display …** | Switch only the named monitor. Pick **Home · Physical desktop** or a direction such as **1 above · Display 5**. The checkmark shows the current view. |
| **Assign a virtual page to an edge** | Choose the virtual display, its physical monitor, and a direction. **Unassign this page** frees just that virtual display. |
| **Adjust how far to push** | Choose how much farther the mouse must move once it reaches an edge. **Light** is the shortest push, **Medium** is the default, and **Firm** is the longest. |
| **Align pointer between monitors** | Match two numbered guides across a shared edge. A checkmark identifies a saved correction. Choose **Use Windows layout** inside the editor to reset that pair. |
| **Watch the window-drag demo** | Watch a disposable window travel out and back. **Stop the demo and go home** ends the tour. **Cancel the waiting demo** cancels a tour waiting for display setup. |
| **Test frame rate and colors (5 seconds)** | With the pointer on a virtual page, press **Ctrl+Alt+M** to test that page. On Home, the disabled row tells you to open a virtual page first. |
| **Display status and timing…** | See the physical and virtual display counts, monitor modes, active pages, and the latest test result. |
| **Display setup and repair** | Open the setup commands below. |
| **Exit EdgeMonitor** | Close the app and its views. The virtual driver stays installed. |

**Inside Display setup and repair**

| Command | What it does |
| --- | --- |
| **Open Windows Display Settings…** | Open the Windows diagram to identify, arrange, or extend displays. |
| **Refresh the display list** | Ask EdgeMonitor to read the current Windows layout again. |
| **Extend disconnected virtual displays** | Attach installed virtual displays that Windows has disconnected from the desktop. |
| **Restart as administrator for elevated apps…** | Approve the Windows prompt to use edge gestures while Task Manager or another administrator app has focus. This option appears when EdgeMonitor is running with regular permissions. |
| **Install the virtual display driver…** | Start the bundled driver setup. Appears when EdgeMonitor sees no active virtual displays. |
| **Clear all page assignments…** | After confirmation, return every panel home and free every saved page for reassignment. Windows stay on their displays. |

**Ctrl+Alt+Home** brings every monitor home. **Ctrl+Alt+End** toggles pause. A shortcut appears beside its command when EdgeMonitor successfully registers it with Windows.

## What gets measured

Windows supplies each virtual page as an extended display. EdgeMonitor uses Windows Graphics Capture and Direct3D 11 to present that display on a physical panel. Apps keep their own windows and receive mouse and keyboard input on the page.

The built-in test draws animated color bars on the virtual display. It reports the panel refresh rate, source frames drawn per second, and capture frames submitted per second. In SDR it also checks three reference colors in the GPU output buffer. The reported times cover software capture and submission. Measuring light at the panel requires external equipment. [Windows test results](RELEASE.md#tested-on-windows)

<details>
<summary><strong>Display setup and troubleshooting</strong></summary>

**If switching stops while Task Manager has focus**, click a regular window to restore gestures. Windows can stop delivering relative mouse movement to EdgeMonitor while an elevated app is active. If Windows itself moves your pointer onto an assigned virtual display, EdgeMonitor follows it and shows the page on its assigned monitor. Move back onto that monitor’s physical desktop to return home.

For full gesture control with elevated apps, choose **Display setup and repair → Restart as administrator for elevated apps…** and approve the Windows prompt. This applies to the current session. Exit EdgeMonitor and launch it normally to return to regular permissions. **Display status and timing** shows the current permission level.

Open **Display status and timing** and compare its counts with Windows Display Settings. If Windows shows a detached virtual display, open **Display setup and repair**, choose **Extend disconnected virtual displays**, then **Refresh the display list**. If the driver is installed but Windows shows no virtual monitors, check the virtual adapter in Device Manager and its configured modes. Keep a physical panel as the main display.

EdgeMonitor reads the live Windows arrangement, including portrait orientation and vertical offsets. For similar text size and color appearance, match the virtual and physical displays' Windows scaling and HDR settings. Test colors in SDR for exact byte comparisons.

</details>

<details>
<summary><strong>Files, driver and removal</strong></summary>

Preferences, pointer alignments and page assignments live in <code>%LOCALAPPDATA%\EdgeMonitor\settings.ini</code>. The virtual driver reads its configured VDDPATH or <code>C:\VirtualDisplayDriver\vdd_settings.xml</code>.

Choose **Exit EdgeMonitor** before removing its extracted folder. The virtual adapter remains available to other software. To remove it too, uninstall **Virtual Display Driver** from **Device Manager → Display adapters**. That removes its virtual outputs for every app that uses them.

The Windows app executable is unsigned. The package includes the upstream signed driver catalog and its license. [Virtual Display Driver 26.12.3](https://github.com/VirtualDrivers/Virtual-Display-Driver/releases/tag/26.12.3) · [Driver license](driver/LICENSE.txt)

</details>

[Download checksum](docs/downloads/EdgeMonitor-Windows-x64.zip.sha256) · [Build instructions](BUILD.md) · [Release notes](RELEASE.md)
