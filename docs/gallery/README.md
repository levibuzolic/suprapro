# Dashboard gallery

These **1280 × 480** frames come from the [Mac preview](../../desktop/README.md) one second into the same simulated drive unless noted. Open an image at full size to inspect the type, tick marks and edges. Sport and Lab use simulated data. The separate [Manager gallery](manager/README.md) covers the demo and the live renderer, including Cooling, Fuel, Drive, Vector’s directional history and the [Health screen](manager/README.md#diagnostics-and-display-states). The upstream SupraLink release uses the original dashboard.

[Sport](#sport) · [Lab](#lab) · [Original screens](#original-screens) · [Display modes](#display-modes) · [Settings and data states](#settings-and-data-states)

## Sport

See the [instrument design study](../dashboard-design.md) for racing HUD references. Its first sketch became [Apex](#apex).

### Overview

Boost defaults to −5 through 15 PSI with the red outer line off. Compare the same frame with a [20 PSI high mark](boost-mark.png). The amber triangle and number show the highest boost over the last 30 seconds. The tyre panel pairs each pressure with its temperature.

![Overview with boost, six engine readings, four tyres and pedal inputs](sport-1-0.png)

### Sprint

Speed sits between the boost dial and a G-meter. The fading line traces five seconds of acceleration and braking. The outer ring starts at 1.0 g and expands in 0.5 g steps.

![Sprint showing 108 km/h, boost, oil and intake temperatures and a G-force trail](sport-2-0.png)

### Grip

The centre panel breaks combined G into lateral and longitudinal readings. The tyres and pedals stay visible alongside the trail.

![Grip showing cornering forces, tyre pressures and temperatures, accelerator and brake](sport-3-0.png)

## Lab

Run `./tools/preview.sh --tour` on macOS to see the five layouts in motion. Press **Space** to freeze the simulated drive, then **1–5** to compare the same readings. **T** restarts the tour. [Design notes and references](../dashboard-design.md) explain the differences.

### Apex

A short rev strip sits over speed. The front pair of tyres is at the top of the diagram. Wheel colour tracks the matching temperature.

![Apex with live boost, compact rev strip, speed, oil and coolant temperatures, tyres and pedals](lab-1-0.png)

### Orbit

The scale around speed reads thousands of RPM. The blue boost bar grows right from atmospheric pressure, while vacuum extends left in white.

![Orbit with a central tachometer, boost bar, engine readings, pedal inputs and G-meter](lab-2-0.png)

### Shift

An RPM light strip spans the top. Brake and accelerator rise on opposite sides of speed. Compare [braking with 1% accelerator](lab-braking-3.png) and the [hot fixture in mixed units](lab-units-3-2.png).

![Shift with a large speed readout, upright pedal bars and RPM lights](lab-3-0.png)

### Trace

Three graphs share an eight-second window. Each vertical scale fits the visible samples and labels its upper and lower bounds. Each dot at the right edge corresponds to the number beside it. [Stale input](lab-4-2.png) leaves held numbers and clears the traces.

![Trace with synchronised boost, accelerator and brake histories](lab-4-0.png)

### Vector

Wheel readings sit beside a five-second G trail. The signed bars use the same direction labels as the plot. Compare [missing readings](lab-5-3.png).

![Vector showing wheel positions, G trail, speed, directional gauges and five-second peak](lab-5-0.png)

## Original screens

These five pages use the **Native** layout. The [comparison table](#display-modes) links to the same readings in every display mode.

### Home

![Home with original boost dial, pedal bars, engine readings and tyre panel](native-1-0.png)

### Oil & Cooling

![Oil pressure, margin, temperature, coolant and cooling system activity](native-2-0.png)

### Intake & Fuel

![Intake temperatures, manifold pressure, fuel rail pressure, lambda and fuel level](native-3-0.png)

### Ignition

![Six cylinder ignition angles and engine timing](native-4-0.png)

### G Meter

![Original G-meter with lateral and longitudinal forces and oil pressure](native-5-0.png)

## Display modes

**Native** spaces the instruments across the screen. **Centred** preserves the original 1172 × 446 canvas with black margins. **Stock** stretches that canvas to fill the display. Compare the small dial numbers and lettering at 100% zoom.

| Page | Native | Centred | Stock |
| --- | --- | --- | --- |
| Home | [Native](native-1-0.png) | [Centred](centred-1-0.png) | [Stock](stock-1-0.png) |
| Oil & Cooling | [Native](native-2-0.png) | [Centred](centred-2-0.png) | [Stock](stock-2-0.png) |
| Intake & Fuel | [Native](native-3-0.png) | [Centred](centred-3-0.png) | [Stock](stock-3-0.png) |
| Ignition | [Native](native-4-0.png) | [Centred](centred-4-0.png) | [Stock](stock-4-0.png) |
| G Meter | [Native](native-5-0.png) | [Centred](centred-5-0.png) | [Stock](stock-5-0.png) |

## Settings and data states

| Sport Overview | Examples |
| --- | --- |
| Boost scale | [35 PSI maximum with a 20 PSI high mark](boost-custom.png) |
| Boost sweep ends | [Flat](sweep-0.png) · [Soft (default)](sport-1-0.png) · [Round](sweep-2.png) |
| Mixed units | [−0.3 to 1.0 bar](units-1.png) · [−30 to 100 kPa](units-2.png) · Numbers continue beyond the scale |
| Tyre temperatures | [Cool at 46 seconds](tyres-cool.png) · [Warm at 6 seconds](tyres-warm.png) · [Approaching hot at 16 seconds](tyres-hot.png) |
| Pedal bar edges | [1% accelerator and partial brake at 5.625 seconds](pedals.png) · [Full accelerator](sport-1-1.png) |
| Simulated conditions | [Hot](sport-1-1.png) · [Stale](sport-1-2.png) · [Missing](sport-1-3.png) |

## Updating the gallery

Run `./tools/preview.sh --gallery` on macOS after a design change. The script builds the preview, checks the captures and updates the PNGs linked here. Inspect the changed images and commit them with the design. Run `./tools/preview.sh --check-gallery` to compare a fresh render with the gallery without overwriting it.
