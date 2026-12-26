# Racing instruments at 1280 × 480

[Next study · centre-screen gauges and manual laps](gauge-study/README.md) compares ten SupraPro concepts with Apple, Porsche, Hyundai and racing displays.

The [five live experiments](gallery/README.md#lab) share a clock, units and simulated data. Run `./tools/preview.sh --tour` on macOS, or press **L** in the preview. Pause once and switch pages to compare what you can pick out at a glance.

| Layout | Reference and question to test |
| --- | --- |
| [Apex](gallery/lab-1-0.png) | The [GT7 race display](https://www.gran-turismo.com/images/c/i16HBxihYqSTHO.jpeg) groups speed and revs. Can a shorter strip free enough room for the engine temperatures and wheel diagram? |
| [Orbit](gallery/lab-2-0.png) | Look at the compact instruments in this [Forza Motorsport cockpit](https://www.presse-citron.net/app/uploads/2023/10/Forza-motorsport-test-8-1024x576.jpg) and the optional telemetry panel in [Forza's spectator controls](https://forza.net/news/forza-motorsport-update-12-release-notes). Try reading speed and RPM at one focus point while boost and G sit at the sides. |
| [Shift](gallery/lab-3-0.png) | Compare the [F1 24 cockpit lights](https://www.operationsports.com/wp-content/uploads/2024/04/f1-24-gameplay-details.png?fit=1200%2C674) with a wider light strip and separate vertical pedals. Which is easier to read during a simulated pull, lights or an arc? |
| [Trace](gallery/lab-4-0.png) | [iRacing's pedal timelines](https://www.iracing.com/seasons/2026-s2/) and the [GT7 Data Logger](https://www.gran-turismo.com/us/news/00_5736734.html) suggest looking back after an input. Can you see where boost drops relative to braking? |
| [Vector](gallery/lab-5-0.png) | The [GT7 dual-dial view](https://www.gran-turismo.com/images/c/i1xA6ggV8CaXd.jpg) gives a circular radar its own space. Here a large circular plot shows simulated acceleration alongside the four wheels. Is the G trail easier to follow here than in Orbit? |

The screens use original shapes and local type. The game imagery is linked for reference only. The synthetic signals illustrate layout and motion, with no claim about how a particular car responds.

## Earlier Sprint sketch

This static 1280 × 480 sketch uses the preview’s type, boost gauge and simulated readings. Compare it with [Sprint](gallery/sport-2-0.png) and [Overview](gallery/sport-1-0.png). The sketch is separate from the live preview and regression gallery.

![Speed and RPM grouped above two temperatures, with a four-wheel temperature diagram over the pedal bars](instrument-study.png)

## Sketch decisions

- **Group speed and RPM.** In both the [GT Sport cockpit](https://www.gran-turismo.com/images/c/i1iziaoBZ9XpGuH.jpg) and [GT7 race display](https://www.gran-turismo.com/images/c/i16HBxihYqSTHO.jpeg), the shift strip sits close to a large speed readout. Moving the strip into the middle panel shortens the distance between readings. The tradeoff is less peripheral visibility than the full-width strip.
- **Use position as an icon.** The four tyre indicators at lower left in the [GT7 race display](https://www.gran-turismo.com/au/gt7/manual/race/02) suggest a compact way to show the wheels. The sketch uses two axles and four coloured rectangles. Pressure stays white, temperature gets a degree sign and matches the wheel colour. Check whether front and rear remain clear without the corner labels.
- **Give the numbers priority.** Notice the lighter scale lettering and small units in the [GT7 twin-dial view](https://www.gran-turismo.com/images/c/i1xA6ggV8CaXd.jpg). Keep the preview’s condensed tabular system digits with a footed 1 and Avenir Next Demi Bold labels. These are local choices. The screenshots don't identify the game's fonts.
- **Keep both pedals explicit.** ACCEL and BRAKE leave 220 px for each horizontal bar, up from 158 px. An unfamiliar pair of pedal icons would save little more. For a future replay page, the [GT7 Data Logger](https://www.gran-turismo.com/us/news/00_5736734.html) shows how aligned time traces can connect pedal input with lateral G.

Apex uses the compact diagram. Vector adds explicit corner labels. Compare both with the rows in Sport Overview to judge how much space the diagram earns.
