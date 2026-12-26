# SupraPro telemetry references

- [Live telemetry](../native/manager/telemetry.h) defines the supported instruments, request schedule, validity and expiry.
- [MOST reader](../native/manager/most_reader.h) and [synthetic tests](../native/manager/test_most.cpp) cover Manager routing. [Signal decoding](../native/telemetry/dashboard.h) is inherited from SupraLink.
- [Offline replay](../docs/REPLAY.md) and [parked checks](../docs/SUPRAPRO.md#live-5-parked-checks) cover different validation steps.

## Historical SupraLink evidence

The [signal register](signals.json), [factory telemetry report](../docs/SUPRALINK_FACTORY_TELEMETRY_AND_UI.md), [MOST notes](../docs/MOST.md) and [historical source tree](https://github.com/levibuzolic/suprapro/tree/54542be8bb79c6d13d81866a352b22295515d4cd) document upstream research. Availability on other firmware or collectors does not establish support in Live.
