import re
import subprocess
import sys
import time
import unittest
from pathlib import Path


SIMULATOR = Path(sys.argv.pop(1) if len(sys.argv) > 1 else "./simulador").resolve()
EVENT = re.compile(r"^\[t=(\d+)s\] (CREACION|ELIMINACION|ACCESO|FIN) (.+)$")
CREATION = re.compile(r"archivo=(\d+) tamano=(\d+) B datos=(\d+) indices=(\d+)")
DELETION = re.compile(r"archivo=(\d+) liberados=(\d+)")
ACCESS = re.compile(
    r"archivo=(\d+) tamano=(\d+) B posicion=(\d+) B logico=(\d+) "
    r"fisico=(\d+) desplazamiento=(\d+) B accesos=(\d+) mecanismo=(\w+)"
)
DISK_STATUS = re.compile(
    r"  Disco: usados=(\d+) libres=(\d+) tramos_libres=(\d+) "
    r"mayor_tramo=(\d+) frag_ext=(\d+\.\d+)%"
)


def input_lines(values):
    return "\n".join(map(str, values)) + "\n"


def run_simulator(values=(), *, seed=77, fast=True, args=None, raw_input=None):
    if args is None:
        args = ["--seed", str(seed)]
        if fast:
            args.append("--fast")
    return subprocess.run(
        [str(SIMULATOR), *args],
        input=input_lines(values) if raw_input is None else raw_input,
        capture_output=True,
        encoding="utf-8",
        timeout=15,
        check=False,
    )


def event_lines(output):
    return [
        (int(match[1]), match[2], match[3])
        for line in output.splitlines()
        if (match := EVENT.fullmatch(line))
    ]


class SimulatorTests(unittest.TestCase):
    def successful_output(self, *args, **kwargs):
        result = run_simulator(*args, **kwargs)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stderr, "")
        return result.stdout

    def stat(self, output, name):
        match = re.search(rf"^{re.escape(name)}: (\d+(?:\.\d+)?)", output, re.MULTILINE)
        self.assertIsNotNone(match, f"No se encontró el campo {name!r}")
        return float(match[1]) if "." in match[1] else int(match[1])

    def check_timeline(self, output):
        events = event_lines(output)
        self.assertTrue(events)
        finish, last_event, _ = events[-1]
        self.assertEqual(last_event, "FIN")
        self.assertEqual(self.stat(output, "Tiempo simulado"), finish)
        expected = []
        for second in range(1, finish + 1):
            maintenance = second >= 30 and (second - 30) % 5 == 0
            if maintenance:
                expected.append((second, "ELIMINACION"))
            if second == finish:
                self.assertEqual(second % 2, 0)
                expected.append((second, "FIN"))
            else:
                if second % 2 == 0:
                    expected.append((second, "CREACION"))
                if maintenance:
                    expected.append((second, "ACCESO"))
        self.assertEqual([(time, kind) for time, kind, _ in events], expected)
        return events

    def check_summary(self, output, *, data, indices, total, created, deleted, reads):
        used = data + indices
        self.assertEqual(self.stat(output, "Bloques totales"), total)
        self.assertEqual(self.stat(output, "Bloques ocupados"), used)
        self.assertEqual(self.stat(output, "Bloques libres"), total - used)
        self.assertEqual(self.stat(output, "Bloques de datos"), data)
        self.assertEqual(self.stat(output, "Bloques indice"), indices)
        self.assertAlmostEqual(self.stat(output, "Utilizacion del disco"),
                               100 * used / total, delta=0.00501)
        self.assertEqual(self.stat(output, "Archivos creados"), created)
        self.assertEqual(self.stat(output, "Archivos eliminados"), deleted)
        self.assertEqual(self.stat(output, "Archivos existentes"), created - deleted)
        self.assertEqual(self.stat(output, "Accesos simulados"), len(reads))
        self.assertEqual(self.stat(output, "Lecturas de bloques"), sum(reads))
        self.assertAlmostEqual(self.stat(output, "Promedio de accesos"),
                               sum(reads) / len(reads) if reads else 0, delta=0.00501)

    def check_map_geometry(self, line, map_state):
        match = DISK_STATUS.fullmatch(line)
        self.assertIsNotNone(match)
        used, free, runs, largest = map(int, match.groups()[:4])
        frags = [len(group) for group in re.findall(r"\.+", "".join(map_state))]
        self.assertEqual(used, len(map_state) - sum(frags))
        self.assertEqual(free, sum(frags))
        self.assertEqual(runs, len(frags))
        self.assertEqual(largest, max(frags, default=0))
        self.assertAlmostEqual(float(match[5]), 100 * (free - largest) / free if free else 0,
                               delta=0.00501)

    def check_fixed_trace(self, output, method):
        events = self.check_timeline(output)
        for action in ("ELIMINACION", "ACCESO"):
            self.assertEqual([t for t, kind, _ in events if kind == action][:3], [30, 35, 40])
        block_size = 16 * 1024
        payload = block_size - 4 if method == 2 else block_size
        physical = ["."] * 64
        files = {}
        created = deleted = 0
        pending = None
        reads = []
        for line in output.splitlines():
            if match := EVENT.fullmatch(line):
                kind, body = match[2], match[3]
                if kind == "CREACION":
                    match = CREATION.fullmatch(body)
                    self.assertIsNotNone(match)
                    identifier, size, data, indices = map(int, match.groups())
                    self.assertEqual(size, block_size)
                    self.assertEqual(data, (size - 1) // payload + 1)
                    self.assertEqual(indices, int(method == 3))
                    self.assertNotIn(identifier, files)
                    pending = identifier, data, indices
                    created += 1
                elif kind == "ELIMINACION":
                    match = DELETION.match(body)
                    self.assertIsNotNone(match)
                    identifier, released = map(int, match.groups())
                    self.assertIn(identifier, files)
                    data, indices = files.pop(identifier)
                    self.assertEqual(released, len(data) + len(indices))
                    for block in data + indices:
                        physical[block] = "."
                    deleted += 1
                elif kind == "ACCESO":
                    match = ACCESS.fullmatch(body)
                    self.assertIsNotNone(match)
                    identifier, size, position, logical, number, offset, cost = (
                        map(int, match.groups()[:7])
                    )
                    self.assertIn(identifier, files)
                    self.assertEqual(size, block_size)
                    self.assertLess(position, size)
                    self.assertEqual((logical, offset), divmod(position, payload))
                    self.assertEqual(number, files[identifier][0][logical])
                    self.assertEqual(cost, {1: 1, 2: logical + 1, 3: 2}[method])
                    self.assertEqual(match[8], ("contigua", "enlazada", "indexada")[method - 1])
                    reads.append(cost)
            elif line.startswith("  Ubicacion: "):
                self.assertIsNotNone(pending)
                identifier, data_count, index_count = pending
                pending = None
                addresses = list(map(int, re.findall(r"\d+", line)))
                indices = []
                if method == 1:
                    self.assertEqual(len(addresses), 2)
                    data = list(range(addresses[0], addresses[1] + 1))
                elif method == 2:
                    self.assertTrue(line.endswith("fin"))
                    data = addresses
                else:
                    self.assertIn("I", line)
                    indices = addresses[:1]
                    data = addresses[1:]
                self.assertEqual(len(data), data_count)
                self.assertEqual(len(indices), index_count)
                for block, label in [(n, "D") for n in data] + [(n, "I") for n in indices]:
                    self.assertLess(block, len(physical))
                    self.assertEqual(physical[block], ".")
                    physical[block] = label
                files[identifier] = data, indices
            elif line.startswith("  Disco: "):
                self.check_map_geometry(line, physical)
            elif line.startswith("  Mapa "):
                displayed = re.findall(r"(\d+)([.DI])", line)
                self.assertEqual(displayed, [(str(i), kind) for i, kind in enumerate(physical)])
        self.assertIsNone(pending)
        self.assertGreater(deleted, 1)
        self.assertGreater(len(reads), 1)
        self.assertEqual(physical.count("."), 0)
        self.assertIn("Motivo de finalizacion: espacio insuficiente", output)
        self.check_summary(output, data=physical.count("D"), indices=physical.count("I"),
                           total=64, created=created, deleted=deleted, reads=reads)

    def test_seed_boundaries_reproduce_events(self):
        for method in (1, 2, 3):
            for seed in (0, 2**64 - 1):
                with self.subTest(method=method, seed=seed):
                    values = (1, 64, method, 1, 100)
                    first = self.successful_output(values, seed=seed)
                    self.assertIn(f"semilla={seed}\n", first)
                    events = event_lines(first)
                    self.assertTrue(events)
                    replay = self.successful_output(values, seed=seed)
                    self.assertEqual(events, event_lines(replay))

    def test_cli_help_and_errors(self):
        help_output = self.successful_output(args=["--help"])
        self.assertIn("--seed N", help_output)
        self.assertIn("--fast", help_output)
        self.assertNotIn("SIMULACION", help_output)
        for options in (
            ["--desconocida"], ["--seed"], ["--seed", "-1"], ["--seed", "123x"],
            ["--seed", "18446744073709551616"], ["--fast", "--fast"],
            ["--seed", "1", "--seed", "2"],
        ):
            with self.subTest(options=options):
                result = run_simulator(args=options)
                self.assertNotEqual(result.returncode, 0)
                self.assertTrue(result.stderr.startswith("Error"), result.stderr)

    def test_allocation_schedules_maps_and_statistics(self):
        for method in (1, 2, 3):
            with self.subTest(method=method):
                output = self.successful_output((1, 16, method, 16, 16))
                self.check_fixed_trace(output, method)

    def test_first_maintenance_frees_space_before_creation_and_access(self):
        # Cada geometría queda llena con las catorce creaciones previas a t=30.
        geometries = ((1, 73, 14, 0), (2, 36, 28, 0), (3, 36, 14, 14))
        for method, block, data_count, index_count in geometries:
            with self.subTest(method=method):
                output = self.successful_output((1, block, method, block, block))
                events = self.check_timeline(output)
                before, at_30 = events[:14], events[14:17]
                self.assertEqual([(t, kind) for t, kind, _ in before],
                                 [(t, "CREACION") for t in range(2, 30, 2)])
                self.assertEqual([(t, kind) for t, kind, _ in at_30],
                                 [(30, "ELIMINACION"), (30, "CREACION"), (30, "ACCESO")])
                removed = DELETION.match(at_30[0][2])
                created = CREATION.fullmatch(at_30[1][2])
                accessed = ACCESS.fullmatch(at_30[2][2])
                self.assertIsNotNone(removed)
                self.assertIsNotNone(created)
                self.assertIsNotNone(accessed)
                self.assertEqual(int(removed[2]), int(created[3]) + int(created[4]))
                self.assertEqual(int(created[1]), 15)
                self.assertNotEqual(accessed[1], removed[1])
                self.assertEqual(events[-1][:2], (32, "FIN"))
                self.assertIn("motivo=espacio insuficiente", events[-1][2])
                self.check_summary(output, data=data_count, indices=index_count,
                                   total=data_count + index_count, created=15, deleted=1,
                                   reads=[int(accessed[7])])

    def test_creation_failure_at_first_maintenance_skips_access(self):
        output = self.successful_output((1, 64, 1, 1, 100), seed=19)
        events = self.check_timeline(output)
        self.assertEqual([kind for t, kind, _ in events if t == 30], ["ELIMINACION", "FIN"])
        self.assertRegex(events[-2][2], r"^archivo=\d+ liberados=1 ")
        self.assertRegex(events[-1][2],
                         r"^motivo=espacio insuficiente .* requeridos=2 libres=1 mayor_tramo=1$")
        self.check_summary(output, data=15, indices=0, total=16, created=14, deleted=1, reads=[])

    def test_configuration_errors(self):
        cases = (
            (0, 1, 1, 1, 1), (1, 0, 1, 1, 1), (1, 1, 1, 0, 1), (1, 1, 1, 1, 0),
            (1, 1, 0, 1, 1), (1, 1, 4, 1, 1), (1, 1, 1, 4, 3),
            (-1, 1, 1, 1, 1), (1, "+1", 1, 1, 1), (1, "1.5", 1, 1, 1),
            (1, 1, "3x", 1, 1), (1, 1, 1, 1), ("", 1, 1, 1, 1),
            (1, 1025, 1, 1, 1), (1, 1024, 3, 1, 1), (977, 1, 1, 1, 1),
            ("9" * 128, 1, 1, 1, 1), ("1\x00x", 1, 1, 1, 1),
            (2**64, 1, 1, 1, 1), (2**44, 1, 1, 1, 1), (1, 2**54, 1, 1, 1),
            (1, 1, 1, 1, 2**54),
        )
        for values in cases:
            with self.subTest(values=values):
                result = run_simulator(values)
                self.assertNotEqual(result.returncode, 0)
                self.assertTrue(result.stderr.startswith("Error"), result.stderr)
                self.assertNotIn("CREACION", result.stdout)

    def test_contiguous_failure_with_free_space(self):
        scenarios = (
            ((1, 8, 1, 40, 64), 14, 40, (8, 13, 6)),
            ((1, 16, 1, 8, 56), 3, 68, (3, 4, 2)),
        )
        for values, seed, finish, expected in scenarios:
            with self.subTest(seed=seed):
                output = self.successful_output(values, seed=seed)
                events = self.check_timeline(output)
                self.assertEqual(events[-1][0], finish)
                failure = re.fullmatch(
                    r"motivo=fragmentacion externa tamano=\d+ B requeridos=(\d+) "
                    r"libres=(\d+) mayor_tramo=(\d+)", events[-1][2]
                )
                self.assertIsNotNone(failure)
                required, free, largest = map(int, failure.groups())
                self.assertEqual((required, free, largest), expected)
                self.assertLess(largest, required)
                self.assertGreaterEqual(free, required)
                self.assertIn("Motivo de finalizacion: fragmentacion externa", output)
                self.assertAlmostEqual(self.stat(output, "Fragmentacion externa final"),
                                       100 * (free - largest) / free, delta=0.00501)

    def test_first_file_does_not_fit_and_disk_has_remainder(self):
        output = self.successful_output(raw_input=" 1 \n\t3\n1\n1024\n1024", seed=0)
        self.assertIn("Disco: 1 MB | Bloque: 3 KB | Bloques: 341 | Resto fuera de bloques: 1024 B",
                      output)
        self.assertIn("[t=2s] FIN motivo=espacio insuficiente", output)
        self.check_timeline(output)
        self.check_summary(output, data=0, indices=0, total=341, created=0, deleted=0, reads=[])

    def test_large_disk_uses_64_bit_file_sizes(self):
        output = self.successful_output((8192, 64, 1, 4194304, 4194304), seed=2**64 - 1)
        self.assertIn("semilla=18446744073709551615", output)
        self.assertIn("tamano=4294967296 B datos=65536 indices=0", output)
        self.assertIn("[t=6s] FIN motivo=espacio insuficiente", output)
        self.check_timeline(output)
        self.check_summary(output, data=131072, indices=0, total=131072,
                           created=2, deleted=0, reads=[])

    def test_indexed_file_uses_multiple_index_blocks(self):
        output = self.successful_output((16, 1, 3, 512, 512), seed=2)
        self.assertIn("datos=512 indices=3", output)
        costs = []
        for _, kind, body in self.check_timeline(output):
            if kind == "ACCESO":
                match = ACCESS.fullmatch(body)
                self.assertIsNotNone(match)
                position, logical, offset, cost = map(int, (match[3], match[4], match[6], match[7]))
                self.assertEqual((logical, offset), divmod(position, 1024))
                self.assertEqual(cost, logical // 255 + 2)
                costs.append(cost)
        self.assertTrue(any(cost > 2 for cost in costs), costs)

    def test_real_seconds_equal_the_fast_calendar(self):
        values = 1, 1024, 1, 1024, 1024
        start = time.monotonic()
        output = self.successful_output(values, seed=5, fast=False)
        self.assertGreaterEqual(time.monotonic() - start, 3.8)
        self.assertEqual(output, self.successful_output(values, seed=5))
        self.assertEqual(self.check_timeline(output)[-1][0], 4)

    def test_seed_replays_a_trace_and_range_is_respected(self):
        values = 1, 16, 2, 9, 41
        first = self.successful_output(values, seed=111)
        self.assertEqual(first, self.successful_output(values, seed=111))
        second = self.successful_output(values, seed=112)
        self.assertNotEqual(event_lines(first), event_lines(second))
        for output in (first, second):
            sizes = [int(CREATION.fullmatch(body)[2]) for _, kind, body in event_lines(output)
                     if kind == "CREACION"]
            self.assertGreater(len(set(sizes)), 1)
            self.assertTrue(all(9 * 1024 <= size <= 41 * 1024 and size % 1024 == 0
                                for size in sizes))


if __name__ == "__main__":
    unittest.main(verbosity=2)
