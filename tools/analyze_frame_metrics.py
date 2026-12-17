#!/usr/bin/env python3
"""Summarise opt-in FrameMetrics CSV captures without inventing GPU timings."""
import argparse
import csv
import math
import statistics
import sys


def percentile(values, fraction):
    ordered = sorted(values)
    if not ordered:
        raise ValueError("no samples")
    index = (len(ordered) - 1) * fraction
    lower, upper = math.floor(index), math.ceil(index)
    if lower == upper:
        return ordered[lower]
    return ordered[lower] + (ordered[upper] - ordered[lower]) * (index - lower)


def number(row, field):
    value = row.get(field, "")
    return float(value) if value else None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("csv_path")
    parser.add_argument("--warmup-frames", type=int, default=0)
    parser.add_argument("--warmup-seconds", type=float, default=0.0)
    parser.add_argument("--cpu-only", action="store_true", help="allow a capture with no valid GPU rows")
    parser.add_argument("--tail-frames", type=int, default=0,
                        help="discard this many final CPU frames before GPU coverage checks (max 16 query-ring frames)")
    parser.add_argument("--claim-msaa", help="requested MSAA setting for a result claim")
    parser.add_argument("--claim-fps", type=float, help="FPS claim that requires complete CPU/GPU coverage")
    args = parser.parse_args()

    if args.warmup_frames < 0 or not math.isfinite(args.warmup_seconds) or args.warmup_seconds < 0:
        raise SystemExit("warmup values must be finite and non-negative")
    if args.claim_fps is not None and (not math.isfinite(args.claim_fps) or args.claim_fps <= 0):
        raise SystemExit("--claim-fps must be finite and positive")

    metadata, metadata_values, cpu, gpu = {}, {}, [], []
    cpu_details = {}
    cpu_scopes = []
    with open(args.csv_path, newline="", encoding="utf-8") as source:
        for row in csv.DictReader(source):
            kind = row.get("recordType")
            if kind == "cpuScope":
                cpu_scopes.append(row)
            if kind == "metadata":
                key, value = row.get("metadataKey", ""), row.get("metadataValue", "")
                metadata[key] = value
                metadata_values.setdefault(key, set()).add(value)
            elif kind == "cpu":
                interval = number(row, "frameIntervalMs")
                if interval is not None and math.isfinite(interval) and interval > 0:
                    cpu.append((int(row["frameId"]), interval))
                    cpu_details[int(row["frameId"])] = row
            elif kind == "gpu":
                sample = number(row, "gpuMs")
                if sample is not None and math.isfinite(sample) and sample >= 0:
                    gpu.append((int(row["frameId"]), row.get("gpuPass", ""), sample))

    if args.tail_frames < 0 or args.tail_frames > 16:
        raise SystemExit("--tail-frames must be between 0 and the documented 16-frame query-ring maximum")
    required = ("renderer", "vendor", "version", "resolution", "scene", "entityCount", "effectiveMSAA")
    if not gpu and not args.cpu_only:
        raise SystemExit("missing valid GPU samples; use --cpu-only for a deliberately CPU-only capture")
    if metadata.get("captureComplete") != "true":
        raise SystemExit("capture is incomplete or writer error prevented its completion marker")
    try:
        dropped_rows = int(metadata.get("droppedRows", "0"))
    except ValueError:
        raise SystemExit("invalid droppedRows metadata")
    if dropped_rows:
        raise SystemExit("capture dropped metric rows; it cannot substantiate coverage or FPS claims")
    is_claim = args.claim_msaa is not None or args.claim_fps is not None
    if is_claim:
        unverified = [key for key in required if not metadata.get(key) or metadata[key].lower() in ("unspecified", "unverified")]
        changed = [key for key in ("resolution", "effectiveMSAA") if len(metadata_values.get(key, set())) != 1]
        if unverified or changed:
            raise SystemExit("claim lacks fixed verified conditions: " + ", ".join(unverified + changed))
    if args.claim_msaa:
        actual = metadata.get("effectiveMSAA", "")
        if actual != args.claim_msaa or "fallback" in actual.lower():
            raise SystemExit("refusing an MSAA claim: capture metadata does not prove the requested non-fallback setting")

    cpu = cpu[args.warmup_frames:]
    elapsed = 0.0
    while cpu and elapsed < args.warmup_seconds * 1000.0:
        elapsed += cpu.pop(0)[1]
    if args.tail_frames:
        cpu = cpu[:-args.tail_frames] if len(cpu) > args.tail_frames else []
    intervals = [interval for _, interval in cpu]
    if not intervals:
        raise SystemExit("no CPU frame intervals remain after warmup")
    slowest_count = max(1, math.ceil(len(intervals) * 0.01))
    slowest_mean = statistics.mean(sorted(intervals, reverse=True)[:slowest_count])
    cpu_frame_ids = {frame_id for frame_id, _ in cpu}
    retained_gpu = [sample for sample in gpu if sample[0] in cpu_frame_ids]
    gpu_frame_ids = {frame_id for frame_id, _, _ in retained_gpu}
    if gpu and not args.cpu_only and gpu_frame_ids != cpu_frame_ids:
        raise SystemExit("GPU sample frame IDs are missing or disjoint from retained CPU frames")
    if args.claim_fps:
        if (metadata.get("projectedCpuScopes", "disabled") != "disabled" or
                metadata.get("projectedCpuProfilingAvailable") == "true"):
            raise SystemExit("an FPS claim requires per-call ProjectedGeometry clocks to be disabled")
        if not gpu:
            raise SystemExit("an FPS claim requires valid GPU samples")
        required_passes = {"world", "post", "ui"}
        per_frame = {}
        for frame_id, name, _ in retained_gpu:
            per_frame.setdefault(frame_id, set()).add(name)
        if any(not required_passes.issubset(per_frame.get(frame_id, set())) for frame_id in cpu_frame_ids):
            raise SystemExit("claim lacks world/post/ui GPU samples for every retained CPU frame")
        if 1000.0 / slowest_mean < args.claim_fps:
            raise SystemExit("1% low FPS does not support the requested FPS claim")
    print("conditions=" + ", ".join(f"{key}={metadata.get(key, 'unverified')}" for key in required))
    print(f"frames={len(intervals)} mean_ms={statistics.mean(intervals):.4f} p50_ms={percentile(intervals, .50):.4f} p95_ms={percentile(intervals, .95):.4f} p99_ms={percentile(intervals, .99):.4f} one_percent_low_fps={1000.0 / slowest_mean:.3f}")
    for field in ("simulationMs", "submitMs", "presentMs", "actorSubmissions", "draws",
                  "triangles", "constantBytes", "textureBytes", "uiDraws", "projectedDraws",
                  "uiVertexBytes", "projectedVertexBytes", "shadowDraws", "paletteBytes",
                  "textureBindings", "pipelineStateChanges", "replaySegments",
                  "capturedVertexBytes", "uiTextureBytes", "actorPrepareMs", "actorCaptureMs",
                  "testedBatches", "rejectedBatches", "pointLightsTested", "pointLightsSelected",
                  "pointShadowCandidates", "pointShadowResidents", "pointShadowUpdates",
                  "pointShadowDraws", "pointShadowCpuMs", "waitMs", "imageBarriers"):
        values = [number(cpu_details[frame_id], field) for frame_id in cpu_frame_ids]
        values = [value for value in values if value is not None and math.isfinite(value) and value >= 0]
        if values:
            print(f"cpu.{field} samples={len(values)} mean={statistics.mean(values):.4f} "
                  f"p50={percentile(values, .50):.4f} p95={percentile(values, .95):.4f} "
                  f"p99={percentile(values, .99):.4f} max={max(values):.4f}")
    by_scope = {}
    for row in cpu_scopes:
        if int(row["frameId"]) in cpu_frame_ids:
            by_scope.setdefault(row["cpuScope"], []).append(row)
    for name, rows in sorted(by_scope.items()):
        for field in ("cpuScopeMs", "cpuScopeCalls"):
            values = [number(row, field) for row in rows]
            values = [value for value in values if value is not None and math.isfinite(value) and value >= 0]
            if values:
                print(f"cpu.scope.{name}.{field} samples={len(values)} "
                      f"p50={percentile(values, .50):.4f} p95={percentile(values, .95):.4f} "
                      f"p99={percentile(values, .99):.4f} max={max(values):.4f}")
    if retained_gpu:
        by_pass = {}
        for _, name, value in retained_gpu:
            by_pass.setdefault(name, []).append(value)
        print("gpu_mean_ms=" + ", ".join(f"{name}:{statistics.mean(values):.4f}" for name, values in sorted(by_pass.items())))
        for name, values in sorted(by_pass.items()):
            print(f"gpu.{name} samples={len(values)} p50_ms={percentile(values, .50):.4f} "
                  f"p95_ms={percentile(values, .95):.4f} p99_ms={percentile(values, .99):.4f} "
                  f"max_ms={max(values):.4f}")


if __name__ == "__main__":
    main()
