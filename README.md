# EdgeMonitor

Grab a window by its title bar and drag it through the top edge of your center monitor. Keep holding, pull it back through the bottom edge, and release it on your home desktop. Your left and right monitors keep their own desktops.

**[Download for Windows 11 x64](docs/downloads/EdgeMonitor-Windows-x64.zip?raw=1)** · [Explore the interactive desk](https://zudax09.github.io/EdgeMonitor/) · [Build from source](BUILD.md)

[![Three-monitor desk. The pointer drags a field note up to the purple virtual page and straight back down onto the center monitor, holding the title bar both ways.](media/three-monitor-desk.gif)](https://zudax09.github.io/EdgeMonitor/)

Watch the center monitor and the purple **Notes** page. On the first trip the pointer carries the note both ways. On the second it lets go on Notes, comes home empty-handed, then goes back for the note. Solid frames are physical monitors. Dashed frames are virtual pages. [Pause or step through the desk](https://zudax09.github.io/EdgeMonitor/) · [Watch the three-monitor video](https://zudax09.github.io/EdgeMonitor/assets/three-monitor-desk.mp4)

## Set up your desk

To open a page by pushing past the **top of your center monitor**, first enable the virtual displays in Windows, then assign one to that edge in EdgeMonitor. The virtual display can sit off to the side in Windows and still open above the center monitor when you use the gesture.

### 1. Identify your monitors in Windows

1. Extract the entire ZIP to a folder you want to keep and run **EdgeMonitor.exe**. On first launch, approve the bundled virtual display driver setup. EdgeMonitor supports one to three physical monitors and adds three virtual displays on a fresh setup.
2. Open **Windows Settings → System → Display** and click **Identify**. A number appears on each physical screen. Note which one is your center monitor. Keep a physical monitor as your main display, and keep the physical screens arranged as they sit on your desk.
3. Select each virtual display in the diagram. Choose **Extend desktop to this display** if it is disconnected, then apply the change.

> **Known issue in 0.1.1:** When a virtual display shares a long edge with a physical monitor in Windows, ordinary mouse movement can accidentally take the pointer onto the virtual display. Until this is fixed, drag **only the virtual displays** into a diagonal staircase off an outside corner of your physical group, as shown below. Keep as little shared edge as Windows allows, then click **Apply**. This reduces the chance of an accidental crossing.

![Example display layout. Physical monitors 1 and 2 are landscape, with portrait monitor 3 on their right. Virtual displays 5, 4 and 6 step diagonally up and right from the corner of monitor 3.](media/display-layout.svg)

In this example, **2** is the center monitor. The display numbers on your PC may differ.

### 2. Assign a virtual page above the center monitor

1. Click the **EdgeMonitor icon** in the Windows notification area near the clock. If it is hidden, open the tray overflow. You can also press **Ctrl+Alt+M**. If another app owns that shortcut, try **Ctrl+Alt+Shift+M**.
2. Open **Set page positions**. Its first list contains **virtual displays**. Pick one marked **Unassigned**. If you already have assignments, each entry shows where that page currently opens.
3. In the next list, choose the **physical monitor** you identified as the center. Then choose **Above**. The full path is **Set page positions → virtual display → center monitor → Above**. Repeat with a different virtual display to assign another edge.
4. To check the assignment, reopen the tray and select the **center monitor by name** in the main menu. You should now see **Home** and **1 above**. Select **1 above** to open the page immediately, then **Home** in that same submenu to bring just the center monitor back.

**If a position says “(occupied),”** another virtual display already uses that spot. Pick a free direction, or open the assigned virtual display under **Set page positions** and choose **Clear this assignment**. **“(open from monitor menu)”** means the entire edge borders another physical monitor. You can assign the page there and open it from the monitor’s submenu. For a mouse gesture, choose an edge with an exposed section.

### 3. Try the gesture

Grab a disposable window by its title bar on the center desktop. Aim for an exposed part of the top edge and **keep moving upward after the pointer reaches the edge**. When the page above opens, keep the button down and move the window into view. Now drag down through that page’s bottom edge. Release the button once the window is back on your center desktop.

To leave a window on the virtual page, release the title bar there first. Bring just the pointer back down through the edge. Next time you push up, the window is still there. Moving across a shared physical border still takes the pointer to the neighboring monitor.

## Tray menu guide

| Menu item | When to use it |
| --- | --- |
| **Run product demo** | Watch an automatic walkthrough using a disposable window. **Stop product demo** ends it early. **Cancel pending demo** cancels a tour waiting for a virtual display. |
| **Return all panels home** | Show the original desktops on all physical monitors. Windows you left on virtual pages stay there. Shortcut: **Ctrl+Alt+Home**. |
| **Pause edge navigation** / **Resume edge navigation** | Pause to return all panels home and temporarily turn off edge switching. Resume when you want gestures again. **Ctrl+Alt+End** toggles this when available. |
| **Set page positions** | Assign or move one virtual display to a physical monitor and direction. **Clear this assignment** frees only the selected virtual display. |
| **Each physical monitor’s name** | Switch just that monitor to **Home** or a saved page such as **1 above**. The checkmark shows what it is displaying now. |
| **Edge resistance** | Choose how much extra mouse movement triggers a switch after you reach an exposed edge. **Light** takes the least movement, **Medium** is the default, and **Firm** takes the most. |
| **Run 5-second video test** | Measure frame rates and check colors. Open a virtual page, leave the pointer on it, then use the controls shortcut to start the test. |
| **Display status and timing…** | Check which displays EdgeMonitor detected, their sizes and positions, which page each monitor shows, and the latest video test result. |
| **Windows Display Settings…** | Open the Windows diagram to identify, arrange, or extend your displays. |
| **Rescan displays** | Refresh EdgeMonitor’s display list after changing the Windows layout or connecting a monitor. |
| **Enable detached virtual displays** | Extend virtual displays that are installed but disconnected from the Windows desktop. |
| **Install virtual displays…** | Start the bundled driver setup. This item appears when EdgeMonitor detects no active virtual displays. |
| **Reset page assignments…** | Clear **all** saved positions after confirmation and return all panels home. Your windows stay on their Windows displays. |
| **Exit EdgeMonitor** | Close the app and its views. The virtual driver stays installed. |

## What gets measured

Windows supplies each virtual page as an extended display. EdgeMonitor uses Windows Graphics Capture and Direct3D 11 to present that display on a physical panel. Apps keep their own windows and receive mouse and keyboard input on the page.

The built-in test draws animated color bars on the virtual display. It reports the panel refresh rate, source frames drawn per second, and capture frames submitted per second. In SDR it also checks three reference colors in the GPU output buffer. The reported times cover software capture and submission. Measuring light at the panel requires external equipment. [Results from the launch build](RELEASE.md#tested-on-windows)

<details>
<summary><strong>Display setup and troubleshooting</strong></summary>

Open **Display status and timing** and compare its counts with Windows Display Settings. If Windows shows a detached virtual display, choose **Enable detached virtual displays**, then **Rescan displays**. If the driver is installed but Windows shows no virtual monitors, check the virtual adapter in Device Manager and its configured modes. Keep a physical panel as the main display.

EdgeMonitor reads the live Windows arrangement, including portrait orientation and vertical offsets. For similar text size and color appearance, match the virtual and physical displays' Windows scaling and HDR settings. Test colors in SDR for exact byte comparisons.

</details>

<details>
<summary><strong>Files, driver and removal</strong></summary>

Preferences and page assignments live in <code>%LOCALAPPDATA%\EdgeMonitor\settings.ini</code>. The virtual driver reads its configured VDDPATH or <code>C:\VirtualDisplayDriver\vdd_settings.xml</code>.

Choose **Exit EdgeMonitor** before removing its extracted folder. The virtual adapter remains available to other software. To remove it too, uninstall **Virtual Display Driver** from **Device Manager → Display adapters**. That removes its virtual outputs for every app that uses them.

The Windows app executable is unsigned. The package includes the upstream signed driver catalog and its license. [Virtual Display Driver 26.12.3](https://github.com/VirtualDrivers/Virtual-Display-Driver/releases/tag/26.12.3) · [Driver license](driver/LICENSE.txt)

</details>

[Download checksum](docs/downloads/EdgeMonitor-Windows-x64.zip.sha256) · [Build instructions](BUILD.md) · [Release notes](RELEASE.md)
