# SupraPro · Manager renderer

These 1280 × 480 frames use the [standalone module’s canvas](../../../native/manager/canvas.h) compiled for the host. They are **simulations**. Timing, panel colour, OpenGL presentation and controller behaviour still need a parked test. Compare the [Mac preview](../README.md) at the same timestamp.

| Sport | Lab |
| --- | --- |
| [Overview](overview.png) | [Apex](apex.png) |
| [Sprint](sprint.png) | [Orbit](orbit.png) |
| [Grip](grip.png) | [Shift](shift.png) |
| | [Trace](trace.png) |
| | [Vector](vector.png) |

![Simulated Apex layout in the Manager renderer](apex.png)

Run `./tools/build-manager.sh --gallery` after a shared design change and review the results. Verify with `./tools/build-manager.sh --check-gallery`. See the [Manager build guide](../../SUPRAPRO.md).
