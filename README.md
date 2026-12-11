# EdgeMonitor

Push past the top of your center monitor and carry a window onto the page above it. The window stays there when you come home. Your left and right monitors keep their own desktops.

**[Download for Windows 11 x64](docs/downloads/EdgeMonitor-Windows-x64.zip?raw=1)** · [Explore the interactive desk](https://zudax09.github.io/EdgeMonitor/) · [Build from source](BUILD.md)

[![Animated three-monitor desk. Five virtual pages surround two landscape monitors and a portrait monitor. The pointer carries a field note through the center monitor’s top edge, returns home, and revisits it.](media/three-monitor-desk.gif)](https://zudax09.github.io/EdgeMonitor/)

The solid frames are physical monitors. The dashed frames show five possible virtual page positions. Watch the center monitor and the purple **Notes** page as the field note crosses the edge. When **Ctrl+Alt+Home** appears, the note stays on Notes. [Pause or step through the interactive desk](https://zudax09.github.io/EdgeMonitor/)

## Set up your desk

1. Extract the whole ZIP to a folder you want to keep. Start **EdgeMonitor.exe**. On a fresh installation, approve the bundled virtual display driver setup when Windows asks. EdgeMonitor itself runs as a regular desktop app.
2. Open **Settings → System → Display**. Keep a physical monitor as your main display and extend the virtual outputs. EdgeMonitor supports one to three physical panels and creates three virtual displays on a fresh setup.
3. Open **Set page positions** in the tray menu. To try the crossing pictured above, assign a virtual display to **Above** on your center monitor.

## Try it with a window

On a physical desktop, aim at the middle of an exposed top edge. **Keep moving the mouse upward after the pointer stops.** The extra motion opens a page. Try the same push while holding a window by its title bar, then type on the page. Return home and push through the same edge again to find the window where you left it.

Crossing a shared border moves the pointer directly to the neighboring physical monitor. The page stays open on the monitor you left. Exposed edges can open another page or return home.

| To do this | Use this |
| --- | --- |
| Open controls | **Ctrl+Alt+M** or click the tray icon. If another app owns that shortcut, try **Ctrl+Alt+Shift+M**. |
| Return every panel home | **Ctrl+Alt+Home** |
| Switch directly to a saved page | Choose the monitor and page in the tray menu. |
| Assign a virtual display to an edge | **Set page positions** in the tray menu |
| Pause or resume edge navigation | **Ctrl+Alt+End** |
| Change how hard to push | **Edge resistance** |
| Check the display count, active pages and timing | **Display status and timing** |
| Measure a page | With the pointer on the page, choose **Run 5-second video test**. |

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
