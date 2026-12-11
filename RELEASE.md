# EdgeMonitor 0.1.1 · First release

## The workspace above your desk

Start on your center monitor, carry a window through its top edge, and leave it on the page above. **Ctrl+Alt+Home** brings your physical desktops back. Revisit the page and you can pick up the same window, with its contents and position intact.

This release includes a native Windows app, the signed virtual display driver, source, and a hands-free product demo. The demo moves its own window to a virtual display and revisits it automatically. Doing the same thing with your own window uses the edge gesture. The tour finishes on the physical desktops. [Download the Windows package](docs/downloads/EdgeMonitor-Windows-x64.zip?raw=1)

## Tested on Windows

The original 0.1.0 checks used two 1920 × 1080 landscape panels and a 1080 × 1920 portrait panel to their right. Windows and EdgeMonitor both showed three physical and three extended virtual displays. A center-panel test carried a disposable Notepad window onto the upper page. Its text survived the trip home and back. The shared border into the portrait panel remained usable.

| Five-second test on the 165.0 Hz center panel | Animated source | Capture frames submitted |
| --- | ---: | ---: |
| Started from the normal controls | 165.0 frames/s | 165.0 frames/s |
| Started by the installed demo | 150.5 frames/s | 150.5 frames/s |
| Started by the freshly extracted ZIP's demo | 133.0 frames/s | 133.0 frames/s |

The normal-controls run matched all three SDR reference colors exactly in the GPU output buffer. Its final frame took 1.9 ms from the Windows capture timestamp to software submission. The three runs used the same release build on one Windows 11 PC with an NVIDIA GeForce RTX 3070. The variation shows why the demo measures each run on the viewer's hardware.

## Updated showcase in 0.1.1

The interactive desk shows three physical monitors surrounded by five virtual pages. Follow the pointer through an exposed edge, carry the field note onto the page above the center monitor, and watch the Home shortcut bring all three monitors back. Revisit Notes to find the window where you left it. The Windows tour uses a moving scratchpad, and the site includes a recording from the installed app.

On the same desk, the revised installed tour ran at 126.0 source and 126.0 submitted frames/s on the 165.0 Hz center panel. All three SDR color samples matched. After completion, all three physical panels reported Home and all three virtual displays remained extended. This build includes the page-position menu and the Ctrl+Alt+End pause shortcut.

The final 0.1.1 ZIP was also extracted and run on this desk. Its five-second test measured 134.2 source and 83.2 submitted frames/s at 165.0 Hz. All three SDR samples matched, and all three panels returned home. The executable in that ZIP is byte-for-byte identical to the installed application.

## Included repairs

- The fresh driver configuration supplies usable whole-Hz modes for near-integer panel clocks, including the 165 Hz test desk. It keeps the bundled driver's settings for capabilities such as cursor support and applies the modes to the virtual outputs.
- The video test services presentation events during capture and reports timing only when the frame has a usable timestamp.
- The controls offer **Ctrl+Alt+Shift+M** when another application owns **Ctrl+Alt+M**. The tray menu remains available.

**Requirements** · Windows 11 x64 on an Intel or AMD PC, one to three physical monitors, and administrator access for initial driver setup. The app runs as a regular user.
