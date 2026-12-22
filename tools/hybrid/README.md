# Hybrid swap test tools

Tools for building and testing the hybrid native swaps described in
[docs/native-gameplay/HYBRID_INTEGRATION_PLAN.md](../../docs/native-gameplay/HYBRID_INTEGRATION_PLAN.md).
They need your own File #1 ISO import; nothing here contains game data.

## Build a hybrid game

Build the game from source with `tools/windows/build.py` or `tools/linux/build.py`:
both link the native `game/native` archives (the room camera, analog control and input
owners) into the game (`recomp/CMakeLists.txt`).

## Drive a scenario

```
python tools/hybrid/room_driver.py --exe <reo_recomp.exe> --scenario 0..4 --out <new dir> ^
    --data <import>/data --seconds 150 --move-at 8 --explore --env REO_NATIVE_ROOM_CAMERA=shadow
```

- `--env KEY=VALUE` passes switches to the game (the base driver strips `REO_*`).
- `--explore` walks forward, turns and presses cross in 6-second cycles, which
  crosses camera zones and opens doors.
- Screenshots use `PrintWindow` (`window_capture.py`), so covering windows don't
  end up in them.
- Swap counters print to the run's `stderr.log`, every 1,000 calls and at exit.
