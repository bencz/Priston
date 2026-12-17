import csv
import pathlib
import subprocess
import sys
import tempfile
import unittest


ANALYZER = pathlib.Path(__file__).parents[1] / "tools" / "analyze_frame_metrics.py"
HEADER = ["recordType", "frameId", "simulationMs", "submitMs", "presentMs", "frameIntervalMs",
          "actorSubmissions", "draws", "triangles", "constantBytes", "textureBytes", "gpuPass", "gpuMs",
          "metadataKey", "metadataValue"]


def metadata(key, value):
    return ["metadata"] + [""] * 12 + [key, value]


def cpu(frame, interval):
    return ["cpu", frame, 1, 1, 1, interval, 1, 1, 1, 1, 1, "", "", "", ""]


def gpu(frame, pass_name):
    return ["gpu", frame] + [""] * 9 + [pass_name, 2, "", ""]


class AnalyzeFrameMetricsTests(unittest.TestCase):
    def capture(self, rows, header=HEADER):
        handle = tempfile.NamedTemporaryFile(mode="w", newline="", suffix=".csv", delete=False)
        with handle:
            writer = csv.writer(handle)
            writer.writerow(header)
            writer.writerows(rows)
        self.addCleanup(pathlib.Path(handle.name).unlink)
        return handle.name

    def base_rows(self):
        rows = [metadata("renderer", "vulkan"), metadata("vendor", "test"), metadata("version", "1"),
                metadata("resolution", "1920x1080"), metadata("scene", "fixed"),
                metadata("entityCount", "100"), metadata("effectiveMSAA", "4"),
                metadata("captureComplete", "true")]
        for frame in range(100):
            rows.append(cpu(frame, 20 if frame == 99 else 10))
            rows.extend(gpu(frame, pass_name) for pass_name in ("world", "post", "ui"))
        return rows

    def invoke_analyzer(self, path, *arguments):
        return subprocess.run([sys.executable, str(ANALYZER), path, *arguments], text=True,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    def test_quantiles_and_one_percent_low(self):
        result = self.invoke_analyzer(self.capture(self.base_rows()), "--claim-fps", "50", "--claim-msaa", "4")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("p99_ms=10.1000", result.stdout)
        self.assertIn("one_percent_low_fps=50.000", result.stdout)
        self.assertIn("cpu.submitMs samples=100 mean=1.0000", result.stdout)
        self.assertIn("gpu.world samples=100 p50_ms=2.0000", result.stdout)
        self.assertNotIn("cpu.uiDraws", result.stdout)  # Old captures have no such measurement.
        self.assertNotIn("cpu.pointShadowCpuMs", result.stdout)

    def test_local_light_counters_preserve_missing_and_zero(self):
        fields = ["pointLightsTested", "pointLightsSelected", "pointShadowCandidates",
                  "pointShadowResidents", "pointShadowUpdates", "pointShadowDraws", "pointShadowCpuMs"]
        header = HEADER + [f"reserved{i}" for i in range(18)] + fields
        rows = self.base_rows()
        # Only these two frames measured lighting. An actual zero is a sample;
        # absent measurements in the other rows must not become zeros.
        for row in rows:
            if row[0] == "cpu" and row[1] in (98, 99):
                row.extend([""] * 18)
                row.extend([170, 28, 12, 10, 5, 93, 0.375] if row[1] == 99 else [0] * 7)
        result = self.invoke_analyzer(self.capture(rows, header))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("cpu.pointLightsTested samples=2 mean=85.0000", result.stdout)
        self.assertIn("cpu.pointShadowDraws samples=2 mean=46.5000", result.stdout)
        self.assertIn("cpu.pointShadowCpuMs samples=2 mean=0.1875", result.stdout)

    def test_latency_wait_is_reported_apart_from_submission(self):
        header = HEADER + [f"reserved{i}" for i in range(25)] + ["waitMs", "imageBarriers"]
        rows = self.base_rows()
        for row in rows:
            if row[0] == "cpu":
                row.extend([""] * 25)
                row.append(6.5 if row[1] % 2 else 0.5)
                row.append(40 if row[1] % 2 else 20)
        result = self.invoke_analyzer(self.capture(rows, header))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("cpu.submitMs samples=100 mean=1.0000", result.stdout)
        self.assertIn("cpu.waitMs samples=100 mean=3.5000", result.stdout)
        self.assertIn("cpu.imageBarriers samples=100 mean=30.0000", result.stdout)

    def test_rejects_incomplete_gpu_coverage(self):
        rows = self.base_rows()
        del rows[-3:]
        result = self.invoke_analyzer(self.capture(rows))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("GPU sample frame IDs", result.stderr)

    def test_projected_scopes_and_instrumented_fps(self):
        rows = self.base_rows()
        rows.append(metadata("projectedCpuScopes", "inclusive per-call clocks"))
        rows.append(["cpuScope", 99] + [""] * 28 + ["GeomVertex2D", 0.375, 2])
        header = HEADER + [f"reserved{i}" for i in range(15)] + ["cpuScope", "cpuScopeMs", "cpuScopeCalls"]
        path = self.capture(rows, header)
        result = self.invoke_analyzer(path)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("cpu.scope.GeomVertex2D.cpuScopeMs samples=1 p50=0.3750", result.stdout)
        self.assertIn("cpu.scope.GeomVertex2D.cpuScopeCalls samples=1 p50=2.0000", result.stdout)
        result = self.invoke_analyzer(path, "--claim-fps", "50")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("per-call ProjectedGeometry clocks", result.stderr)

    def test_rejects_fallback_msaa_claim(self):
        rows = self.base_rows()
        rows[6] = metadata("effectiveMSAA", "fallback-0")
        result = self.invoke_analyzer(self.capture(rows), "--claim-msaa", "4")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("refusing an MSAA claim", result.stderr)

    def test_tail_allows_delayed_gpu_query_drain(self):
        rows = self.base_rows()
        del rows[-3:]
        result = self.invoke_analyzer(self.capture(rows), "--tail-frames", "1")
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_rejects_changed_msaa_and_unverified_claims(self):
        changed = self.base_rows()
        changed.insert(7, metadata("effectiveMSAA", "2"))
        result = self.invoke_analyzer(self.capture(changed), "--claim-msaa", "4")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("fixed verified conditions", result.stderr)
        unverified = self.base_rows()
        unverified[5] = metadata("scene", "unverified")
        result = self.invoke_analyzer(self.capture(unverified), "--claim-fps", "50")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("fixed verified conditions", result.stderr)

    def test_rejects_incomplete_dropped_and_one_percent_low_claims(self):
        incomplete = self.base_rows()
        incomplete[7] = metadata("captureComplete", "false")
        result = self.invoke_analyzer(self.capture(incomplete))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("incomplete", result.stderr)
        dropped = self.base_rows()
        dropped.insert(8, metadata("droppedRows", "1"))
        result = self.invoke_analyzer(self.capture(dropped))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("dropped", result.stderr)
        result = self.invoke_analyzer(self.capture(self.base_rows()), "--claim-fps", "60")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("1% low", result.stderr)


if __name__ == "__main__":
    unittest.main()
