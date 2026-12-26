# What belongs beside the Supra’s instruments?

**Try Ember first for a performance display, Alpine for a calmer touring view and Daily for numbers at a glance.** The Supra already gives the driver speed and RPM straight ahead. The 1280 × 480 BMW NBT centre display earns its space by answering other questions. How warm is the oil? Which tyre is different? How did that lap compare?

[Compare ten designs locally](compare.html) · [36 reference images](references.md) · [Design research and video chapters](research.md) · [Earlier racing study](../dashboard-design.md)

Open `compare.html` in a browser from the checkout. Use ← and → to turn the dial, or pick a page by name. Try the three switches on Daily and Enter on Manual laps. No server or account is needed. These are original browser sketches with simulated readings. The app and its [rendered gallery](../gallery/manager/README.md) are unchanged.

## Paired instruments

The [Aston Martin examples](references.md) make three very different impressions with the same basic geometry. Try switching **Tyres** to **Engine**, then move between the first three themes. The centre choice follows you. Oil temperature and boost stay in place, with smaller arcs for coolant and peak boost. RPM only appears in the optional engine summary.

### Ember

![Orange graduated scales, contour lines and tyre readings around a silver coupé](ember.png)

[See the engine summary](ember-engine.png). The numbered scale runs through the coloured band. Its lettering reverses contrast at the live edge. Before animating this, test the moment the edge crosses a digit. The orange is a theme colour. A warning needs its own symbol and text.

### Alpine

![Thin cyan arcs against layered mountain ridges](alpine.png)

[See the engine summary](alpine-engine.png). Narrow sweeps and bright endpoints leave more room around the readings. The dark ridges run behind the instruments so the screen reads as a single landscape. This is the one I would test first at night.

### Champagne

![Ivory instrument bands on a bronze radial background with an engine summary](champagne-engine.png)

[See the tyre diagram](champagne.png). Wide, unmarked arcs give a sense of scale without competing tick labels. Compare the bright area around each number with Alpine in a dim cabin.

The coupé is an original stylised drawing. All three themes use illustrative 40–140 °C and −15 to 30 PSI scales. They are alternatives for a single page in the proposed app. Keep a separate content choice so adding a theme never adds another stop when turning the controller. For NBT, pre-render the background and car, then measure redraw cost for the changing arcs and text.

## Daily

![Oil and coolant, four tyre readings and two supporting measurements](daily.png)

**Keep two areas fixed and let the owner choose the middle.** Oil temperature gets the most space. Coolant stays below it. The right side gives oil pressure and intake temperature a common baseline within each row. The centre fits either a whole axle diagram or one instrument. Compare [Sport Overview](../gallery/sport-1-0.png), which leads with boost and also carries revs and pedals.

![Day treatment with a boost dial in place of the wheel diagram](day.png)

The two changes above are independent in the viewer. Switch between tyres and boost with the palette held constant. Then compare the same measurements in daylight colours. A pale background is worth testing for reflections before considering it as a default.

[Inspect partial data loss](fault.png). Stale oil and missing intake keep their places. The rest of the panel remains usable. A real dial should also clear its sweep, pointer and peak when its source expires.

## Clubsport

![Large boost sweep between smaller oil and coolant instruments](clubsport.png)

**Give the traditional centre dial to boost.** This takes the 911’s hierarchy down to three instruments. Compare the same 104 °C oil and 92 °C coolant with Quiet. The dials make changes of position visible, but their ticks cost space. For this sketch the outer scales span 40–140 °C and boost spans −15 to 30 PSI. The gold arc identifies the primary measurement. It carries no warning meaning. Label scale endpoints before testing with unfamiliar users.

## Quiet

![Three large warm-white temperature readings on black](quiet.png)

**Three values for a night drive.** All three share one unit and equal space. The warm lettering echoes older BMW interiors. Compare with Clubsport by looking away and recalling coolant temperature. If the middle value is mistaken for oil, keep the left-to-right order of Daily across all presets. This is also the simplest fallback for someone who wants no moving graphics.

## Balance

![Four labelled wheel pressures and temperatures beside a lateral G reading and trail](balance.png)

**Make the wheels larger than the plot.** [Vector](../gallery/lab-5-0.png) centres the G display. Here the wheel positions anchor the page, with the front axle on top and tyre pressures aligned by row. The plot shows paired acceleration with a lateral readout. The mint accents identify temperature, without inferring grip. Test whether a reader can name the highest pressure and its corner without consulting a legend.

## Review

![Eight seconds of boost, accelerator and brake history sharing a time axis](review.png)

**Keep this for a stopped review.** Follow one vertical line through all three rows. In this example the accelerator drops before the brake rises. [Trace](../gallery/lab-4-0.png) is the starting point. A future press could freeze the window and rotation could scrub a shared cursor. Leave holes where samples are missing. Brake percentage here is synthetic and needs a validated travel reference before live use.

## Mirror

![One RPM strip over boost, speed and oil temperature](mirror.png)

**Offer speed and revs by choice.** For a passenger or a recording, one wide strip and one number are enough to put boost and temperature in context. This trades away tyres and coolant. Keep [Orbit](../gallery/lab-2-0.png) for someone who wants a round tachometer. The scale is illustrative and conveys no shift instruction.

## Manual laps

![Running third lap, last time and best time of 1 minute 37.48 seconds, 1.14 seconds quicker than the previous best](laps.png)

[Ready](ready.png) · [Session ended](end.png)

**One push starts timing. Each subsequent push finishes the current lap and starts the next at the same instant.** The large time always belongs to the running lap while timing. The right side holds the last result until the next crossing. A driver can read it later. Use only in a closed-course context, with a passenger operating the timer where possible.

| Event | What the viewer does |
| --- | --- |
| First Enter or Start | Begin lap 1. Leave last, best and comparison empty. |
| First mark | Store the elapsed time as both last and best. There is no prior best to compare. |
| Later marks | Subtract the best **before** updating it. A 1:37.48 after a 1:38.62 yields −1.14 s. The sign works without colour. |
| Turn away and return | Continue timing. Enter marks a lap only on this page. |
| End session | Discard the unfinished interval and show the last completed result. Starting again clears the session. Closing the viewer loses it. |

The browser uses a monotonic clock and ignores key auto-repeat. Hundredths are for comparing the layout with motorsport timers. Human reaction and input delivery limit accuracy. There is no position-based delta, sector detection, automatic crossing or claim of official timing.

**Proposed NBT mapping.** The [Manager input callback](../../native/manager/main.cpp) already receives a push edge, rotation and Back. Give push to timing only on this page and keep pause on the other demo pages. Keep Back as exit. Put End session on a separate selectable action next to the timer in the page order while a session is running. That avoids depending on long-press events. The browser uses a separate button for this action. A future review should let the user exclude a mistaken mark and recompute best.

Use the event timestamp if its clock is verified, otherwise sample the monotonic clock in the callback. Keep raw durations and round for display. Check press/release pairing, a held press, two quick presses, changing pages, exit and suspend before relying on it. The current loop polls at roughly 50 ms intervals by design. Neither its latency nor the controller has been measured in the car. The [demo grants](../../native/manager/package.args) cover runner and controller. No GPS input was established for this app. That leaves open what the head unit itself can supply.

## What to let owners change

1. **Pages and order.** Start with paired instruments, Daily and Balance. Let owners hide pages and pin a startup page. Keep the timer opt-in and always start it idle on a new launch.
2. **Content.** In parked setup, pick a preset, then a named region, then a compatible instrument. Allow oil or boost as the main reading, tyres or a single dial in the centre and two scalar readings at right. Prevent duplicates. Keep all four wheels together. Preview changes before saving and offer Restore defaults.
3. **Appearance.** Keep units, boost scale and peak behaviour consistent with [Sport settings](../../desktop/README.md). Let day/night and accent change independently of layout. Reserve distinct text and symbols for actual warnings. Avoid automatic rearrangement when a source disappears.
4. **Fit.** Test a driver-side variant with the main reading on the right as well as the illustrated left position. Wheel labels must keep their vehicle-relative positions. Do not mirror the axle diagram.

Only the paired instruments’ centre selector, Daily switches and timer are interactive here. The rest describes a candidate NBT implementation. For a first native comparison, reuse [Sport components](../../native/sport/frame.h), [history](../../native/sport/boost_history.h) and [trail validity](../../native/sport/trail.h) with the same simulated drive. Keep the demo indicator and the existing comparison modes. Check units, over-range readings, warning, stale and absent states at full size before any hardware evaluation.
