# EdgeMonitor 0.1.8

My right monitor is taller than the other two. When I pushed left from a page on that screen, the pointer went straight onto the center monitor. I wanted to keep that crossing and still get home with the mouse. This update gives each gesture a place on the edge.

[![A field note travels through the center monitor’s top edge and back home with the title bar held](media/three-monitor-desk.gif)](https://zudax09.github.io/EdgeMonitor/)

## A mouse-only way home

Look for the brief **Home** arrow. On a tall screen, push through the exposed strip above or below its neighbor. On three equal screens in a row, push right to open a page beyond the right screen, then push right again through the middle of the same edge. The strip still works after the arrow disappears, even while you’re dragging a window.

## Line up the pointer

If the pointer jumps as it crosses between screens, choose **Align pointer between monitors** in the tray. Match the two pairs of numbered marks across the gap. The white line previews where the pointer will land. **Save alignment** adjusts crossings and the Home guides for that layout. **Use Windows layout** removes the correction. [Alignment guide](README.md#pointer-alignment)

## Other changes since 0.1.3

- Pulling back before a page appears cancels the switch. Fast movements near a virtual display are less likely to trigger a late switch.
- Dragging a window by its title bar leaves room for it to clear neighboring physical screens, including when you pick it up again. Very large windows and custom drag controls can still overlap.
- When an administrator window such as Task Manager has focus, EdgeMonitor follows the pointer if Windows carries it onto an assigned virtual display. Click a regular window to resume normal gestures. For full control with elevated apps, use **Display setup and repair → Restart as administrator for elevated apps…** for that session.

## Download for Windows 11 x64

[Download the portable ZIP](docs/downloads/EdgeMonitor-Windows-x64.zip?raw=1) · [SHA-256](docs/downloads/EdgeMonitor-Windows-x64.zip.sha256)

If you’re updating, choose **Exit EdgeMonitor** in the tray first. Extract the entire **EdgeMonitor-Windows-x64.zip** into a fresh folder and run **EdgeMonitor.exe**. Your existing virtual displays and page assignments carry over. The app is unsigned. First-time driver setup requires administrator approval.

[Set up your desk](README.md#set-up-your-desk) · [Tray menu guide](README.md#tray-menu-guide) · [Three-monitor demo](https://zudax09.github.io/EdgeMonitor/#demo)


## Tested on Windows

I ran the extracted 0.1.8 package on a Windows 11 PC with two 1920 × 1080 landscape monitors and a 1080 × 1920 portrait monitor. The demo carried a disposable window out and back, revisited the saved note, and completed the five-second video test. All three physical panels returned Home and all three virtual displays remained extended.

| Center panel | Animated source | Capture frames submitted | SDR colors |
| --- | --- | --- | --- |
| 165.0 Hz | 135.0 frames/s | 84.0 frames/s | All three samples matched |

These are measurements from one run. The color check samples the GPU output buffer. The submission count measures frames sent to the compositor, which can differ from the number shown by the monitor.

With a temporary alignment profile, I checked five heights in both directions, crossed to a virtual page, verified that the Home strips moved with the correction, and restored Windows alignment. Separate Windows controller and geometry tests covered stacked and split edges, top and bottom alignment, rapid reversals, focus changes, pausing, rotation and simulated reconnects.

The release reuses an existing driver on this PC. A fresh driver installation on a second PC remains untested.

[Earlier releases](https://github.com/Zudax09/EdgeMonitor/releases)
