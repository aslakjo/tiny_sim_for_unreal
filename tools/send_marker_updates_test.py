#!/usr/bin/env python3
"""
Send moving ship marker delta updates to TinySimCesiumViewer marker websocket.

Usage:
  pip install websockets
  python tools/send_marker_updates_test.py --host 127.0.0.1 --port 65522 --hz 5
"""

import argparse
import asyncio
import json
import math
import time

import websockets


BASE_LAT = 58.950469
BASE_LON = 5.799607
METERS_PER_DEG_LAT = 111320.0


def build_update(feature_id: str, t: float, radius_m: float, phase: float) -> dict:
    angle = t * 0.08 + phase
    north_m = radius_m * math.sin(angle)
    east_m = radius_m * math.cos(angle)

    lat = BASE_LAT + north_m / METERS_PER_DEG_LAT
    lon = BASE_LON + east_m / (METERS_PER_DEG_LAT * math.cos(math.radians(BASE_LAT)))
    heading = (math.degrees(angle) + 90.0) % 360.0

    return {
        "id": feature_id,
        "timestamp_ms": int(time.time() * 1000),
        "latitude_deg": lat,
        "longitude_deg": lon,
        "altitude_m": 0.0,
        "speed_mps": 6.0,
        "heading_deg": heading,
        "turn_rate_deg_s": 4.0,
    }


async def run(host: str, port: int, hz: float) -> None:
    interval = 1.0 / hz
    uri = f"ws://{host}:{port}/markers"
    async with websockets.connect(uri) as ws:
        start = time.time()
        while True:
            t = time.time() - start
            for i in range(6):
                update = build_update(f"ship_{i:02d}", t, 1200.0 + (i * 60.0), phase=i * 0.5)
                await ws.send(json.dumps(update))
            await asyncio.sleep(interval)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=65522)
    parser.add_argument("--hz", type=float, default=5.0)
    args = parser.parse_args()
    asyncio.run(run(args.host, args.port, args.hz))


if __name__ == "__main__":
    main()
