#!/usr/bin/env python3
"""
Minimal websocket pose sender for TinySimCesiumViewer.

Usage:
  pip install websockets
  python tools/send_pose_test.py --host 127.0.0.1 --port 65521
"""

import argparse
import asyncio
import json
import time

import websockets


def build_pose(t: float) -> dict:
    base_lat = 58.950469
    base_lon = 5.799607
    speed_mps = 50.0
    meters_per_deg_lat = 111320.0

    lat = base_lat + (speed_mps * t) / meters_per_deg_lat
    lon = base_lon

    return {
        "timestamp_ms": int(time.time() * 1000),
        "latitude_deg": lat,
        "longitude_deg": lon,
        "altitude_m": 70.0,
        "roll_deg": 0.0,
        "pitch_deg": 0.0,
        "heading_deg": 0.0,
    }


async def run(host: str, port: int, hz: float) -> None:
    interval = 1.0 / hz
    uri = f"ws://{host}:{port}/pose"
    async with websockets.connect(uri) as ws:
        start = time.time()
        while True:
            now = time.time() - start
            payload = build_pose(now)
            await ws.send(json.dumps(payload))
            await asyncio.sleep(interval)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=65521)
    parser.add_argument("--hz", type=float, default=2.0)
    args = parser.parse_args()

    asyncio.run(run(args.host, args.port, args.hz))


if __name__ == "__main__":
    main()
