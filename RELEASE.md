# EdgeMonitor 0.1.8

## Align the pointer between monitors

Open **Align pointer between monitors** in the tray and choose a pair. Line up two numbered guides across the gap, then move the pointer to see a white preview. Saving adjusts pointer crossings and the Home guides together. Choose **Use Windows layout** to remove a correction. Calibration is optional and leaves the Windows layout untouched.

## A mouse-only way home

Shared borders still take you to the next physical screen. A brief **Home** arrow marks where to push when another monitor occupies some or all of the way back. If three screens line up, push right through the rightmost edge to open a page, then push through the middle of that same edge to bring just that screen home. You can keep holding a window the whole way. The gesture stays available after the arrow disappears.

## Dragging beside another monitor

When you drag a window onto a virtual page, EdgeMonitor uses the size of the window and where you grabbed its title bar to keep it clear of neighboring physical screens. Drag back to return home, or release the window to use the full page. This also works when you pick the window up again. Oversized windows and custom drag controls can still overlap a neighboring screen.

## Fast edge gestures

If you pull back before a page appears, EdgeMonitor cancels the switch. When you keep pushing, the pointer lands just inside the page at the position you reached along the edge. You can immediately drag back home.

When a virtual display borders a physical screen in Windows, a fast movement can overshoot the last visible pixel. EdgeMonitor now lets Windows land the pointer on that pixel when the active pointer boundary protects the hidden display. It keeps the boundary in place while switching and checks where the pointer landed before showing the new page. Your Windows layout and saved page assignments stay in place.

## Dragging Task Manager between displays

While Task Manager has focus, Windows can withhold the mouse movement that normally triggers an edge gesture. EdgeMonitor now follows the pointer when Windows carries it onto an assigned virtual display and shows that page on its physical monitor. Normal gestures resume when you click a regular window.

If the virtual display sits elsewhere in the Windows layout, choose **Display setup and repair → Restart as administrator for elevated apps…** to use the full set of gestures with administrator windows. This setting lasts for one session.

## A clearer tray menu

To visit a saved page, click **Open on** beside the monitor you want. On a horizontal desk, the menu shows **Left**, **Center**, or **Right** alongside each display number and model. A checkmark shows which page is open.

To choose where a gesture leads, use **Assign a virtual page to an edge**. Pick a virtual display, its physical monitor, and a direction. Occupied directions name the display using them. Driver and recovery commands are grouped under **Display setup and repair**. [Tray menu guide](README.md#tray-menu-guide)

## The workspace above your desk

Hold a window by its title bar. Drag up through the center monitor’s top edge, then down through the virtual page’s bottom edge. Release the window back on your home desktop. The other two monitors stay put.

The three-monitor animation opens with that round trip. It then shows how to leave the note on its page and come back for it. The Windows walkthrough also carries its own window out and back before the persistence and video tests. [Watch the three-monitor video](https://zudax09.github.io/EdgeMonitor/assets/three-monitor-desk.mp4) · [Download for Windows](docs/downloads/EdgeMonitor-Windows-x64.zip?raw=1)

## Tested on Windows

Using a temporary profile on a landscape and portrait pair, I checked five mouse crossings in both directions, entered and left a virtual page across the corrected border, and confirmed the Home guides moved with it. Reset restored the original crossing. Isolated tests covered stacked and split edges, a single exposed strip, focus changes, pause, rotation, and simulated unplug and reconnect. Physical alignment across the bezels requires a visual check at the desk.

Version 0.1.7 marked both exposed sections on the portrait screen. Crossing the shared middle still reached the center monitor. A separate test profile on the same PC put a page beyond the left monitor, whose whole right edge touches the center screen. A second push left brought a held window home without overlapping the center. The Windows controller tests also exercised three equal screens in a row, including a side page on the middle screen. Geometry tests covered vertical stacks, narrow gaps and fitted pages.

On the three-monitor desk, a 680 × 375 test window used to extend 349 pixels onto the portrait monitor when entering the page above the center screen. With 0.1.6, six straight and diagonal round trips at three window heights showed no overlap at the measured positions. Four trips included releasing the window and picking it up again. Both exposed sections of the portrait monitor’s left edge returned it home, and the shared middle still led to the center screen.

The extracted 0.1.6 ZIP’s five-second test measured 156.8 source and 96.2 submitted frames/s on the 165.0 Hz center panel. All three SDR samples matched.

On the three-monitor desk, reversing direction by 64 pixels during capture startup used to open a late page on each monitor. Version 0.1.5 canceled all three switches and completed 24 rapid round trips across the three panels with regular permissions. A disposable window traveled up and back on both landscape panels with its title bar held, and the pointer crossed the shared portrait border in both directions. The controller tests exercise 200 round trips across four simulated Windows layouts, including full and partial shared edges.

The 0.1.5 ZIP’s five-second test measured 127.2 source and 81.2 submitted frames/s on the 165.0 Hz center panel. All three SDR samples matched. With EdgeMonitor running as administrator and a regular application focused, four more center-panel round trips completed near the original flicker location.

On the three-monitor desk, Windows placed virtual Display 5 directly above the left physical monitor. With Task Manager focused, the pointer crossed onto Display 5 while the regular app received no relative mouse movement. In 0.1.4, a continuous title-bar drag brought Task Manager down to the left desktop and back onto Display 5 before the mouse button was released. Only the left monitor switched. After focus returned to a regular window, all three monitors responded to their assigned top edges without a display refresh.

During the 0.1.4 administrator test, the center page briefly closed and reopened while Task Manager retained focus. The 0.1.4 packaged demo measured 142.0 source and 88.2 submitted frames/s at 165.0 Hz. All three SDR color samples matched.

On the installed 0.1.3 build, the two identical landscape panels appeared as **Left** and **Center**, with the portrait panel marked **Right**. We paused and resumed switching, opened the center monitor’s saved page from its submenu, and ran **Test frame rate and colors (5 seconds)** there. The 165.0 Hz panel measured 133.5 source and 78.5 submitted frames/s. All three SDR reference colors matched. The Home command returned all three physical monitors to their desktops, and all three virtual displays remained extended.

The installed 0.1.2 tour completed its first window crossing back onto the home desktop about four seconds after launch. Its five-second test on the 165.0 Hz center monitor measured 141.5 source and 83.0 submitted frames/s. All three SDR color samples matched and all three physical monitors reported Home after the tour.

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

**Requirements** · Windows 11 x64 on an Intel or AMD PC, one to three physical monitors, and administrator access for initial driver setup. The app runs as a regular user by default.
