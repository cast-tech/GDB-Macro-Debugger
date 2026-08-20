import subprocess
import re
import time

try:
    from python_profiler import start_if_requested

    start_if_requested()
except Exception:
    pass
try:
    from profiling_utils import Timer
except Exception:
    Timer = None


class GdbLineInstructionsExtractor:
    def __init__(self, exe, source, macro_lines, logger=None):
        self.exe = exe
        self.source = source
        self.macro_lines = macro_lines
        self.offset = 0
        # Simple cache to avoid repeated gdb subprocess calls for identical commands
        self._gdb_cache = {}
        self.logger = logger

    def get_all_line_instructions(self):
        start = time.perf_counter()
        all_line_instructions = {}
        output = self.run_gdb_cmd([f"file {self.exe}", "info functions", "maint info line-table"])

        all_line_instructions = {
            line: self._get_line_instruction_addresses(output, line) for line in self.macro_lines
        }
        elapsed = time.perf_counter() - start
        if self.logger is not None:
            self.logger.info("get_all_line_instructions: %.6fs", elapsed)
        else:
            print(f"get_all_line_instructions: {elapsed:.6f}s")

        return all_line_instructions

    def _get_line_instruction_addresses(self, output, line):
        ranges = self._extract_line_instructions_address_range(output, line)

        return [
            item
            for start, end, func in ranges
            for item in self._get_all_instructions_of_range(start, end, func)
        ]

    def run_gdb(self, args):
        return subprocess.run(["gdb", "--batch"] + args, capture_output=True, text=True)

    def run_gdb_cmd(self, commands):
        # Use a cache key based on the exact sequence of commands
        key = tuple(commands)
        if key in self._gdb_cache:
            return self._gdb_cache[key]

        args = [token for cmd in commands for token in ("-ex", cmd)]
        start = time.perf_counter()
        if Timer:
            with Timer("gdb_cmd"):
                gdb_command = self.run_gdb(args)
        else:
            gdb_command = self.run_gdb(args)

        elapsed = time.perf_counter() - start
        if self.logger is not None:
            self.logger.debug("gdb_cmd: %.6fs", elapsed)
        else:
            print(f"gdb_cmd: {elapsed:.6f}s")

        out = gdb_command.stdout
        # Cache the output for identical future queries
        try:
            self._gdb_cache[key] = out
        except Exception:
            # In the unlikely event caching fails, just ignore and return output
            pass

        return out

    def _extract_line_instructions_address_range(self, output, line):
        ranges = []
        addrs = self._collect_matching_line_addresses(output, line)

        if not addrs:
            return ranges

        info_all = self._query_info_line_for_addresses(addrs)
        ranges = self._parse_line_ranges(info_all)
        return self._merge_overlapping_ranges(ranges)

    # Collect all addresses that correspond to the requested source line, then query gdb once for them
    def _collect_matching_line_addresses(self, output, line):
        # Regex to parse line-table entries
        entry_re = re.compile(r"^\s*\d+\s+(\d+)\s+(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+)")
        addrs = []

        for entry in output.splitlines():
            m = entry_re.match(entry)
            if m and int(m.group(1)) == int(line):
                addrs.append(m.group(3))

        return addrs

    # Batch all "info line" queries in a single gdb invocation to avoid spawning many subprocesses
    def _query_info_line_for_addresses(self, addrs):
        cmds = [f"file {self.exe}"] + [f"info line *{addr}" for addr in addrs]
        return self.run_gdb_cmd(cmds)

    def _parse_line_ranges(self, info_all):
        ranges = []
        # Extract start/end/func triples from the aggregated output
        for m2 in re.finditer(
            r"starts at address (0x[0-9a-fA-F]+) <([^>]+)> "
            r"and ends at (0x[0-9a-fA-F]+) <[^>]+>",
            info_all,
        ):
            start = m2.group(1)
            func_name = m2.group(2).split("+")[0]
            end = m2.group(3)
            ranges.append((start, end, func_name))
        return ranges

    def _merge_overlapping_ranges(self, ranges):
        # Merge overlapping ranges
        ranges.sort(key=lambda x: x[0])
        merged = []
        for start, end, func in ranges:
            if not merged:
                merged.append([start, end, func])
                continue

            last_start, last_end, last_func = merged[-1]

            # Merge only if overlapping AND same function
            if start <= last_end and func == last_func:
                merged[-1][1] = max(last_end, end)
            else:
                merged.append([start, end, func])

        return merged

    def _get_disassembled_addresses(self, start, end):
        dis_output = self.run_gdb_cmd([f"file {self.exe}", f"disassemble {start}, {end}"])
        addresses = re.findall(r"^\s*(0x[0-9a-fA-F]+)", dis_output, re.MULTILINE)
        return addresses, dis_output

    # Return function name corresponding to a given address.
    def _get_function_name_from_address(self, addr):
        info_symbol_output = self.run_gdb_cmd([f"file {self.exe}", f"info symbol {addr}"])
        match = re.match(r"^(.+?)\s*\+\s*(0x[0-9a-fA-F]+|\d+)", info_symbol_output)
        if match:
            return match.group(1)
        return None

    # Return the start address of a function as integer.
    def _get_function_start_address(self, function_name):
        info_address_output = self.run_gdb_cmd(
            [f"file {self.exe}", f"info address {function_name}"]
        )
        match = re.search(r"at address\s+(0x[0-9a-fA-F]+)", info_address_output)
        if match:
            return int(match.group(1), 16)
        return None

    # Convert absolute addresses to offsets relative to function start.
    def _compute_relative_offsets(self, addresses, func_start_addr, func):
        return [(hex(int(addr, 16) - func_start_addr), func) for addr in addresses]

    def _get_all_instructions_of_range(self, start, end, func):
        addresses, dis_output = self._get_disassembled_addresses(start, end)

        if addresses:
            first_addr = addresses[0]
            function_name = self._get_function_name_from_address(first_addr)
            if function_name:
                func_start_addr = self._get_function_start_address(function_name)
                if func_start_addr is not None:
                    return self._compute_relative_offsets(addresses, func_start_addr, func)

        return [
            (addr, func) for addr in re.findall(r"^\s*(0x[0-9a-fA-F]+)", dis_output, re.MULTILINE)
        ]
