# Centre display research

[Ten concepts](README.md) · [Visual comparisons](references.md) · Checked 26 December 2026

The strongest precedent for the Supra is a pairing. Hyundai shows what belongs on a performance page in the centre console. Porsche shows how much to remove when the driver has one task. Apple shows how to change the appearance without relearning where to look.

These observations come from public talks, manufacturer images, manuals and game documentation. The design recommendations are interpretations for the custom NBT app. The references describe different platforms and model years. They establish neither Supra signal availability nor compatibility with a particular firmware.

## Apple design sessions

For a short viewing list, start at **12:08**, **13:20** and **14:49** in the [WWDC24 design session](https://developer.apple.com/videos/play/wwdc2024/10112/). Apple presented this as next-generation CarPlay. Compare the design exercises against the [2025 Aston Martin CarPlay Ultra launch gallery](https://www.apple.com/newsroom/2025/05/carplay-ultra-the-next-generation-of-carplay-begins-rolling-out-today/).

| Jump into the talk | What to compare | Supra experiment |
| --- | --- | --- |
| [03:31](https://developer.apple.com/videos/play/wwdc2024/10112/?time=211) and [04:42](https://developer.apple.com/videos/play/wwdc2024/10112/?time=282) | Type weight, stroke width, corner radius and arc extent vary separately. | Keep one boost calculation. Compare soft ends and a thin pointer against [existing sweep choices](../../desktop/README.md). |
| [05:54](https://developer.apple.com/videos/play/wwdc2024/10112/?time=354) and [06:06](https://developer.apple.com/videos/play/wwdc2024/10112/?time=366) | Adding a needle and ticks changes how visibly the scale divides into intervals. | Clubsport uses major ticks for orientation and digits for the exact reading. Remove minor ticks if they blur on the software canvas. |
| [07:51](https://developer.apple.com/videos/play/wwdc2024/10112/?time=471) | A light linear treatment and a circular treatment carry equivalent functions. | Compare Day against Daily with the centre choice held constant. Colour and content should be separate settings. |
| [11:41](https://developer.apple.com/videos/play/wwdc2024/10112/?time=701) and [12:08](https://developer.apple.com/videos/play/wwdc2024/10112/?time=728) | Self-contained gauges combine into layouts. A large circle can have narrow linear neighbours. | Keep the centre instrument replaceable. Do not shrink a four-corner tyre diagram into a single numeric slot. |
| [13:20](https://developer.apple.com/videos/play/wwdc2024/10112/?time=800) | Long, shallow panels favour linear scales. | The Supra screen is 8:3. Three equal circles could each be at most 427 px across even before margins. A strip gives Mirror an entire row for numbers. |
| [14:49](https://developer.apple.com/videos/play/wwdc2024/10112/?time=889) and [16:14](https://developer.apple.com/videos/play/wwdc2024/10112/?time=974) | A reserved region holds changing information, including vehicle details. | Let the owner decide what stays there. No cycling away from a measurement just as someone looks across. |

### What shipped

Compare the first two pictures in the [board](references.md). The same tyre view is legible between a pair of fine green instruments or prominent red arcs. The latter directs more attention to the rings. For Daily the tyres are the reason to look over, so remove the surrounding rings entirely. In the map and album-art views, the central subject changes shape while the outer readings remain easy to locate.

The radio, climate and paired-widget pictures are particularly useful. They show the centre display from the seating position. The widget pair groups information into adjacent blocks with their own internal alignment. Our equivalent is a wheel group plus two scalar values. The driver already has access to media and climate elsewhere.

### Other Apple resources

- [WWDC24 architecture at 06:00](https://developer.apple.com/videos/play/wwdc2024/10111/?time=360) describes vehicle-specific rendering assets delivered during pairing. [07:03](https://developer.apple.com/videos/play/wwdc2024/10111/?time=423) covers areas supplied by the vehicle. This explains the variety of visuals. It gives us no reusable Supra artwork.
- [WWDC25 widgets at 10:52](https://developer.apple.com/videos/play/wwdc2025/278/?time=652) demonstrates the larger typography used in the car. [Turbocharge your app at 03:41](https://developer.apple.com/videos/play/wwdc2025/216/?time=221) covers disabled interaction and [04:31](https://developer.apple.com/videos/play/wwdc2025/216/?time=271) covers glanceability. A reading should make sense before the controller is touched.
- [Apple Developer](https://developer.apple.com/carplay/) provides public session pages with transcripts and downloads and directs vehicle integration to MFi. [WWDC26 at 15:19](https://developer.apple.com/videos/play/wwdc2026/212/?time=919) covers CarPlay Simulator in Device Hub for app testing. I found no public Ultra dial editor or gauge asset pack in the [design catalogue](https://developer.apple.com/design/resources/). No Apple login or CarPlay integration is needed to compare these NBT sketches.

## Porsche across generations

| Vehicle or application | Evidence | Implication |
| --- | --- | --- |
| [Taycan interior, 2019](https://newsroom.porsche.com/en/2019/products/porsche-taycan-interior-digital-clear-sustainable-18432.html) | Classic centres power. Map changes the centre. Full Map clears the dials. Pure strips the scene back to essentials. | Allow a change of task to remove the gauge structure entirely. Quiet and Review should not have to fit inside Clubsport. |
| [911 GT3, 2022 model](https://newsroom.porsche.com/en_US/2021/products/porsche-911-gt3-motorsport-technology-world-premiere-23656.html) | An analogue tachometer sits between reduced digital areas. Track Screen fixes tyre pressure and water temperature at left and leaves choice on the right. | Preserve a familiar group and customise one area. This earlier hybrid cluster is a useful contrast to the later fully digital model. |
| [911 Carrera and GTS, 2024 reveal](https://newsroom.porsche.com/en_PME/2024/products/porsche-new-911-world-premiere-hybrid-36322.html) | The 12.6-inch digital panel offers up to seven views, including a five-dial Classic arrangement. | A heritage option can coexist with reduced layouts. Five circles across the Supra would leave only 256 px per instrument before spacing. |
| [911 GT3, October 2024](https://newsroom.porsche.com/en/2024/products/porsche-the-new-911-gt3-double-premiere-37595.html) | Track Screen retains tyre, oil, water and fuel information. The digital tach can rotate its 9,000 RPM cutoff to the top. | Consistent marker position can be useful. Keep the Supra’s own boost range and mark settings. The Porsche cutoff has no relevance to this engine. |
| [Track Precision in PCM, 2020](https://newsroom.porsche.com/en/2020/digital/porsche-track-precision-app-digital-trainer-20817.html) | A large signed difference dominates one centre-screen view. Automatic timing uses GPS with a selected or created track. | Borrow the signed comparison for a completed lap. Elapsed time alone cannot tell whether two cars are at the same place on track. |

These are Porsche product references. The production Ultra pictures above are from Aston Martin.

## Centre consoles and games

**[Hyundai N Mode, Gen5W manual](https://ownersmanual.hyundai.com/ivi/STD_GEN5W/AVNT/GEN/English/002_Features_nmode.html).** Compare the annotated main view, lap list and graph on the board. Oil and coolant, a configurable performance area, G and timing coexist with car setup. The strongest idea is the separate widget editor. Bringing the entire main screen over would give timing and car controls equal priority with the gauges. Keep setup out of the driving pages.

**[GT7 race display](https://www.gran-turismo.com/au/gt7/manual/race/02) and [Data Logger](https://www.gran-turismo.com/us/news/00_5736734.html).** The race overlay puts information around the road scene. A centre console has no road scene to protect. Move the wheel group inward, enlarge it and retain corner labels. Save the logger’s graph alignment for a separate review task. Compare [Apex and Vector](../gallery/README.md#lab).

**[Forza Motorsport Update 12](https://forza.net/news/forza-motorsport-update-12-release-notes).** Spectator mode allows a driver telemetry panel alongside other configurable overlays. The cockpit screenshot on the board illustrates the compact HUD, a different mode. Borrow the choice of which panels appear. Avoid asking people to position individual widgets with a rotary dial.

## Evidence and evaluation

High confidence in the pictured arrangements and explicitly described features. Colour, apparent size and readability in press photography depend on exposure, camera position and scaling. There are no measured glance times here. [The signal report](../SUPRALINK_FACTORY_TELEMETRY_AND_UI.md) documents candidate sources and gaps. [SupraPro](../SUPRAPRO.md) currently uses simulated readings.

Compare Daily with [Overview](../gallery/sport-1-0.png) and Balance with [Grip](../gallery/sport-3-0.png) at equal physical size. Use matched readings, vary which page appears first and record first-answer time and wrong-corner errors. Ask for oil temperature, the highest-pressure wheel and whether intake data is current. Then change the centre module and repeat. Prefer the layout that reduces errors without requiring more controller actions. Repeat from both seat positions in a parked evaluation before claiming real-world readability.
