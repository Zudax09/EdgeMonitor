# EdgeMonitor showcase

The demo lets a Windows user watch one panel change desktops, find the same demo window on a saved page, and read the result of a real capture test. A frame rate appears only after the probe supplies it. The installed tray control and direct launcher are the entry points.

## Surface

The native showcase window looks like a field instrument. The two overlapping screen outlines identify EdgeMonitor. The stage label and six-segment strip track the ordered demonstration. A heading describes the current operation, followed by the observed display or test data. Full-width result lines keep units with their values. The footer always offers **Stop demo**.

Stage changes update the native text in place. Moving the actual window between Windows display rectangles explains page travel. There is no decorative animation. The error stage carries the controllerâ€™s explanation.

## Implementation and review

Use the sizing, color roles and fonts in `src/showcase.hpp`. Segoe UI labels and Consolas readings use installed Windows fonts. Standard Win32 labels expose text to accessibility tools and a native push button supports pointer input and keyboard activation. The controller shows the window without taking foreground focus. Scale with the monitor and wrap contents before sizing the result area.

Use one visual line for the six stages. Keep the stage name, workspace identity and measurements aligned between screens so a viewer can follow the same window away and back. The public desk diagram uses a second screen outline above the center panel to explain the same movement.

For release, launch the installed demo, follow the six stages on the actual panel and verify the displayed readings against the diagnostic result. Check that **Stop demo** and completion return the displays home. Check the long multiline result on the narrowest supported screen. Inspect the installed executable path and confirm saved page assignments survive.
