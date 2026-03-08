# TinySimCesiumViewer

Standalone Unreal + Cesium pose viewer that receives camera pose over websocket on port `65521`.

## Pose Websocket API

- Endpoint: `ws://0.0.0.0:65521/pose`
- JSON object fields:
  - `timestamp_ms` number
  - `latitude_deg` number
  - `longitude_deg` number
  - `altitude_m` number (meters above sea level)
  - `roll_deg` number
  - `pitch_deg` number
  - `heading_deg` number

Example:

```json
{
  "timestamp_ms": 1710000000000,
  "latitude_deg": 59.911491,
  "longitude_deg": 10.757933,
  "altitude_m": 120.0,
  "roll_deg": 0.0,
  "pitch_deg": -5.0,
  "heading_deg": 90.0
}
```

## Build and Run

1. Open `TinySimCesiumViewer.uproject` in Unreal Engine 5.3+.
2. Ensure Cesium for Unreal plugin is installed and enabled.
3. Add a Cesium georeference + tileset in your level.
4. Press Play (or package and run standalone).

Command-line rebuild helper:

- Rebuild: `./tools/rebuild.sh`
- Clean rebuild: `./tools/rebuild.sh --clean`
- Windows rebuild: `tools\rebuild_windows.bat`
- Windows clean rebuild: `tools\rebuild_windows.bat --clean`

Editor launch helper:

- Open with latest installed UE: `./tools/open_ue.sh`
- Regenerate project files, then open: `./tools/open_ue.sh --regen`

The game mode auto-spawns `ACesiumViewControllerActor`, starts websocket ingest on `65521`, and drives the camera pose from incoming samples.

## Motion

- Interpolates between the two latest accepted pose samples.
- Stale timestamps are ignored.
- Invalid ranges are rejected (`lat/lon`, NaN/inf).
- If updates stop, the last pose is held.

## Test Sender

- Install dependency: `pip install websockets`
- Run:
  - `python tools/send_pose_test.py --host 127.0.0.1 --port 65521 --hz 2.0`

## Marker Streaming

Marker streaming is enabled through `UMarkerStreamingManagerComponent` on `ACesiumViewControllerActor`.

- Static snapshot channel (WFS-style bootstrap): loaded at startup from `MarkerBootstrapData::BuildInitialSnapshot()`.
- Dynamic delta channel: websocket on port `65522`, endpoint `ws://0.0.0.0:65522/markers`.

Dynamic update payload example:

```json
{
  "id": "ship_00",
  "timestamp_ms": 1710000000000,
  "latitude_deg": 58.9507,
  "longitude_deg": 5.8012,
  "altitude_m": 0.0,
  "heading_deg": 45.0,
  "speed_mps": 8.2,
  "turn_rate_deg_s": 2.0
}
```

Local test sender for moving ships:

- `python tools/send_marker_updates_test.py --host 127.0.0.1 --port 65522 --hz 5`

Performance controls are exposed in `MarkerStreamingManager` details:

- `SpawnRadiusMeters`, `DespawnRadiusMeters` (hysteresis)
- `UpdateIntervalSeconds` (interest update cadence)
- `MaxSpawnOperationsPerUpdate`, `MaxDespawnOperationsPerUpdate` (frame spike control)
- `SpatialCellSizeDeg` (spatial index granularity)
