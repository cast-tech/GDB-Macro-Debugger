import os
import subprocess
from pathlib import Path
import copy
import logging
import re
import shutil
import shlex
import ast
import errno
import threading

# Adding current directory to Python path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

debugger_improvement_path = Path(__file__).resolve().parent.parent
sys.path.append(str(debugger_improvement_path))

from helpers import *
from compilation import split_command

macro_info_collector_path = Path(__file__).resolve().parent.parent / "macro_info_collector"
sys.path.append(str(macro_info_collector_path))
import collect_macro_info

gdb.events.before_prompt.connect(before_prompt_handler)
project_file = None
last_cpp = None
working_dir = os.getcwd()

MACRO_NAV_PIPE = "/tmp/macro_nav_pipe"

pipe_fd = None


def ensure_pipe():
    if not os.path.exists(MACRO_NAV_PIPE):
        os.mkfifo(MACRO_NAV_PIPE)


def open_pipe():
    global pipe_fd

    if pipe_fd is not None:
        return

    try:
        pipe_fd = os.open(MACRO_NAV_PIPE, os.O_WRONLY | os.O_NONBLOCK)

    except OSError as e:
        if e.errno == errno.ENXIO:
            # No reader yet
            pipe_fd = None
        else:
            gdb.write(f"[pipe open error] {e}\n")


def close_pipe():
    global pipe_fd

    if pipe_fd is not None:
        try:
            os.close(pipe_fd)
        except Exception:
            pass

        pipe_fd = None


def write_to_pipe(message: str):
    global pipe_fd

    if pipe_fd is None:
        open_pipe()

    if pipe_fd is None:
        return

    try:
        os.write(pipe_fd, (message + "\n").encode())

    except OSError as e:
        # Reader disconnected
        if e.errno in (errno.EPIPE, errno.EBADF):
            close_pipe()
        else:
            gdb.write(f"[pipe write error] {e}\n")


ensure_pipe()


def setup_file_logger(log_file="subprocess.log", level=logging.INFO, append=True):
    file_mode = "a" if append else "w"
    logging.basicConfig(
        filename=log_file,
        filemode=file_mode,
        level=level,
        format="%(asctime)s [%(levelname)s] %(message)s",
    )
    return logging.getLogger(__name__)


def cleanup_logger(log_file="subprocess.log", logger=None):
    if logger:
        for handler in logger.handlers[:]:
            handler.close()
            logger.removeHandler(handler)
    if os.path.exists(log_file):
        os.remove(log_file)


def is_gnu_compiler(compiler):
    return compiler in ("g++", "gcc")


logger = setup_file_logger()


class CompilerFlagsExtractor:
    def __init__(self):
        self.objfiles = gdb.objfiles()

    def get_build_dir(self, objfile):
        exe = objfile.filename
        try:
            # Run readelf
            result = subprocess.run(
                ["readelf", "--debug-dump=info", exe],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )

            # Combine stdout and stderr to search for the line
            output_lines = result.stdout.splitlines() + result.stderr.splitlines()

            for line in output_lines:
                if "DW_AT_comp_dir" in line:
                    # Extract everything after the colon
                    parts = line.split(":", 1)
                    if len(parts) == 2:
                        path = parts[1].strip()
                        # Remove extra info like "(indexed string: 0x2)"
                        if "):" in path:
                            path = path.split("):", 1)[1].strip()
                        return path
            return None

        except Exception as e:
            print(f"Error running readelf: {e}")
            return None

    def get_compilers_flags(self):
        results = {}

        for objfile in self.objfiles:
            compiler, flags, source_files, build_dir = self.get_flags_for_objfile(objfile)
            results[objfile] = {
                "compiler": compiler,
                "flags": flags,
                "source_files": source_files,
                "build_dir": build_dir,
            }

        return results

    def make_dry_run(self, build_dir):
        result = subprocess.run(
            "make --dry-run", cwd=build_dir, capture_output=True, text=True, shell=True
        )

        return result

    def make_rebuild_dry_run(self, build_dir):
        # Re-run with -Bn to force a full dry-run
        result = subprocess.run(
            "make -Bn", cwd=build_dir, capture_output=True, text=True, shell=True
        )
        output = result.stdout.strip()

        return result

    def get_gcc_commands(self, build_dir, dry_run_rebuild=False):
        if dry_run_rebuild:
            result = self.make_rebuild_dry_run(build_dir)
        else:
            result = self.make_dry_run(build_dir)

        # Split output into lines
        lines = result.stdout.split("\n")
        # Filter only lines with gcc/cc
        gcc_commands = []
        for line in lines:
            if re.match(r"^(gcc|cc|/usr/bin/gcc|g\+\+|/usr/bin/g\+\+|/usr/lib/llvm.*/clang)", line):
                # Remove &&\ at the end of line if present
                if line.endswith("&&\\"):
                    line = line[:-3]

                gcc_commands.append(line)

        return gcc_commands

    def get_compiler(self, cmd_line):
        compiler = None
        major_version = None
        minor_version = None
        patch_version = None

        tokens = cmd_line.split()

        first_token = tokens[0]
        if first_token.startswith("/"):
            # The first token is the absolute path to the compiler!
            compiler = first_token
        elif first_token == "GNU":
            # Format: GNU C++17 11.4.0 -mtune=generic ...

            # 1. Try to find version to act smart (e.g. use g++-11)
            ver_match = re.search(r"(\d+)\.(\d+)\.(\d+)", cmd_line)
            if ver_match:
                major_version = ver_match.group(1)
                minor_version = ver_match.group(2)
                patch_version = ver_match.group(3)

            compiler = "gcc"

        return compiler, major_version, minor_version, patch_version

    def parse_compile_command(self, cmd_line):
        compiler, major_version, minor_version, patch_version = self.get_compiler(cmd_line)
        tokens = shlex.split(cmd_line)

        flags = []

        # Start at 1 to skip the compiler command itself
        i = 1
        n = len(tokens)

        bin_file = False

        while i < n:
            token = tokens[i]

            if token == "-o":
                # Skip the current "-o" AND the next token (the output filename)
                i += 1
                bin_file = True
                continue

            if token == "-c":
                i += 1
                continue

            if token.startswith("-"):
                flags.append(token)
            else:
                if bin_file is True:
                    bin_file = False

                else:
                    # Catch includes or other arguments that don't start with "-"
                    flags.append(token)

            i += 1

        return compiler, flags

    def extract_compiler(self, text):
        for line in text.splitlines():
            m = re.search(r"\]\s*(.+)", line)
            if m:
                # Extract the compile command line string
                cmd_line = m.group(1).strip()
                # Parse compiler name and version from command line
                compiler, major_version, minor_version, patch_version = self.get_compiler(cmd_line)
                return compiler, major_version, minor_version, patch_version
        return None, None, None, None

    def get_cmd_line(self, line, compiler):
        if "clang" in compiler:
            m = re.search(r"\]\s*(.+)", line)
            if m:
                cmd_line = m.group(1).strip()
                compiler, flags = self.parse_compile_command(cmd_line)
                return compiler, flags, cmd_line
        elif is_gnu_compiler(compiler):
            return compiler, None, line
        return compiler, None, None

    def get_compilation(
        self, compiler, cmd_line, flags, major_version, minor_version, patch_version
    ):
        if not cmd_line:
            return compiler, None
        if "clang" in compiler:
            return compiler, split_command(flags)
        elif is_gnu_compiler(compiler):
            parts = shlex.split(cmd_line)
            compiler = parts[0]
            return compiler, split_command(parts[1:], major_version, minor_version, patch_version)
        return compiler, None

    def find_compilation_for_file(
        self,
        commands,
        compiler,
        build_dir,
        project_file,
        major_version,
        minor_version,
        patch_version,
    ):
        for line in commands:
            compiler, flags, cmd_line = self.get_cmd_line(line, compiler)
            if not cmd_line:
                continue

            compiler, compilation = self.get_compilation(
                compiler, cmd_line, flags, major_version, minor_version, patch_version
            )
            if not compilation:
                continue

            for source in compilation.files:
                source_path = os.path.normpath(os.path.join(build_dir, source))
                if source_path == project_file:
                    return compiler, compilation.flags, compilation.files
        return None, None, None

    def get_flags_for_objfile(self, objfile):
        exe = objfile.filename
        try:
            # Extract the embedded GCC command line section from the binary
            output = subprocess.check_output(
                ["readelf", "-p", ".GCC.command.line", exe], stderr=subprocess.DEVNULL
            )

            text = output.decode()
            # Parse compiler info (name + version)
            compiler, major_version, minor_version, patch_version = self.extract_compiler(text)

            if compiler is None:
                return None, None, None, None

            build_dir = self.get_build_dir(objfile)

            # If GNU compiler (gcc/g++), try to reconstruct full compile commands, first try standard dry-run
            commands = (
                self.get_gcc_commands(build_dir) if is_gnu_compiler(compiler) else text.splitlines()
            )
            # If GNU compiler (gcc/g++), try to reconstruct full compile commands, second try rebuild standard dry-run
            if (is_gnu_compiler(compiler)) and not commands:
                commands = self.get_gcc_commands(build_dir, True)

            # Find the correct compilation command for this specific file
            compiler, flags, files = self.find_compilation_for_file(
                commands,
                compiler,
                build_dir,
                project_file,
                major_version,
                minor_version,
                patch_version,
            )
            return compiler, flags, files, build_dir

        except subprocess.CalledProcessError:
            return None, None, None, None


def get_current_macro_mapping():
    state_singleton = StateSingleton.create()

    key = build_macro_key(
        state_singleton.state[StateFields.FILE], state_singleton.state[StateFields.EXECUTED_LINES]
    )
    return state_singleton.macro_mapping.get(key)


def get_mapping_data(mapping):
    definition_file_path = mapping[MacroInfoFields.FILE]
    lines = mapping[MacroInfoFields.LINES]
    instrs_dict = mapping[MacroInfoFields.INSTRUCTIONS]
    return definition_file_path, lines, instrs_dict


def _advance_macro_state(executed_line, lines, instrs_dict, definition_file_path):
    state_singleton = StateSingleton.create()
    instrs = _get_macro_line_instructions(executed_line, lines, instrs_dict, definition_file_path)
    state_singleton.state[StateFields.LINE_INDEX] += 1
    state_singleton.last_pc[0] = get_current_pc()
    state_singleton.state[StateFields.INSTRUCTIONS] = instrs


def _handle_missing_executed_line(macro_op, get_out_of_nested=False):
    state_singleton = StateSingleton.create()
    if state_singleton.step_stack:
        # Getting out of nested macro when there is no instructions at all, so bringing back previous state
        tmp_instrs = state_singleton.state[StateFields.INSTRUCTIONS]
        state_singleton.state = state_singleton.step_stack[-1]
        state_singleton.step_stack.pop()
        if get_out_of_nested:
            state_singleton.state[StateFields.GET_OUT_OF_NESTED] = True
        state_singleton.state[StateFields.INSTRUCTIONS] = tmp_instrs
        macro_op.step_to_next()
    else:
        # in case of breakpoint is hit the state for outer macros is not preseved so when getting out from nested macro
        # try to find instruction in entry one level higher if found initilize state with it and continue
        try_restore_macro_state()


class MacroStep(gdb.Command):
    """Step into first executing line of macro definition. Usage: macro_step"""

    def __init__(self):
        super().__init__("macro_step", gdb.COMMAND_USER)

    def invoke(self, argument, from_tty):
        _adapt_macro_mapping()

        line, file_path = get_current_line()
        norm_file_path = normalize_path(file_path)

        if line is None or file_path is None:
            gdb.write("Cannot determine current source location.\n")
            return

        state_singleton = StateSingleton.create()

        executed_lines = state_singleton.state[StateFields.EXECUTED_LINES]
        executed_line = state_singleton.state[StateFields.EXECUTED_LINE]

        key = self._prepare_state(line, norm_file_path, executed_lines, executed_line)

        if str(key) in state_singleton.macro_mapping:
            self.step_to_next()
        else:
            key = self._prepare_state(line, file_path, executed_lines, executed_line)
            if str(key) in state_singleton.macro_mapping:
                self.step_to_next()
            else:
                write_to_pipe(f"##MSG:Not in macros mapping for ({norm_file_path}, {line}).")
                gdb.write(f"Not in macros mapping for ({norm_file_path}, {line}).\n")

    def step_to_next(self):
        state_singleton = StateSingleton.create()
        mapping = get_current_macro_mapping()
        if mapping is None:
            return

        definition_file_path, lines, instrs_dict = get_mapping_data(mapping)
        executed_line = self._resolve_executed_line(instrs_dict)
        state_singleton.state[StateFields.EXECUTED_LINE] = executed_line

        if executed_line is None:
            _handle_missing_executed_line(self)
            return

        _advance_macro_state(executed_line, lines, instrs_dict, definition_file_path)
        state_singleton.state[StateFields.CURR_MACRO_CALL_FILE] = definition_file_path

    def _resolve_executed_line(self, instrs_dict):
        state_singleton = StateSingleton.create()
        zero_detected, executed_line = self.analyze_instrs(instrs_dict)

        if executed_line is not None:
            state_singleton.state[StateFields.INSTRUCTIONS] = instrs_dict.get(executed_line, [])

        # when doing macro step when in macro call line before call there are tokens (ex. if (DEBUG_ENABLED) ) the
        # current instruction pc is showing to instruction of "if (" so as i have inserted tokens of same line before
        # macro call in nested macro I execute them when doing macro_step to reach the first instruction of that macro
        if zero_detected and executed_line is not None:
            # As True is given to function that means the instructions must be executed that are instructions
            # of same macro call line before it
            _execute_macro_line_instructions(True)
            offset = get_function_offset()
            executed_line = next((k for k, v in instrs_dict.items() if offset in v), None)

        return executed_line

    # Analysing if the current pc is instruction after barier 0 if yes that means that in macro call line before call
    # there are another tokens corresponding to which instructiond must be executed
    def analyze_instrs(self, instrs_dict):
        zero_detected = False
        executed_line = None
        ZERO = 0
        offset = get_function_offset()

        for k, v in instrs_dict.items():
            if ZERO in v and offset in v:
                zero_index = v.index(ZERO)
                pc_index = v.index(offset)

                # PC happens later → mark zero_detected
                if pc_index > zero_index:
                    zero_detected = True

            # Normal PC detection logic
            if offset in v:
                executed_line = k
                break

        return zero_detected, executed_line

    def _build_key(self, executed_line, executed_lines):
        key = None
        state_singleton = StateSingleton.create()
        if executed_lines and executed_line:
            lines = executed_lines[:]
            line = int(state_singleton.state[StateFields.EXECUTED_LINE])
            curr_macro_call_file = state_singleton.state[StateFields.CURR_MACRO_CALL_FILE]

            key = (str(curr_macro_call_file), line) + tuple(map(int, executed_lines))
            lines.insert(0, line)

        is_in_macro_mapping = self._is_in_macro_mapping(key)
        if is_in_macro_mapping and executed_line:
            state_singleton.set_state(
                {
                    StateFields.ACTIVE: True,
                    StateFields.FILE: curr_macro_call_file,
                    StateFields.LINE: line,
                    StateFields.LINE_INDEX: 0,
                    StateFields.INSTRUCTIONS: None,
                    StateFields.EXECUTED_LINES: lines,
                    StateFields.KEY: key,
                }
            )

        return key

    def _prepare_state(self, line, norm_file_path, executed_lines, executed_line):
        state_singleton = StateSingleton.create()
        if executed_line is None and executed_lines is None:
            key = (str(norm_file_path), int(line))
            executed = [line]
            state_singleton.set_state(
                {
                    StateFields.ACTIVE: True,
                    StateFields.FILE: norm_file_path,
                    StateFields.LINE: line,
                    StateFields.EXECUTED_LINES: executed,
                    StateFields.KEY: key,
                }
            )
        else:
            state_singleton.step_stack.append(copy.deepcopy(state_singleton.state))
            key = self._build_key(executed_line, executed_lines)

        return key

    def _is_in_macro_mapping(self, key):
        return str(key) in StateSingleton.create().macro_mapping


# GDB command to perform  macro_next step logic
class MacroNext(gdb.Command):
    """Step over the current macro line to next macro line without descending into nested macros. Usage: macro_next"""

    def __init__(self):
        super().__init__("macro_next", gdb.COMMAND_USER)

    def invoke(self, argument, from_tty):
        line, file_path = get_current_line()
        if line is None or file_path is None:
            gdb.write("Cannot determine current source location.\n")
            return

        state_singleton = StateSingleton.create()
        norm_file_path = normalize_path(file_path)
        key = state_singleton.state[StateFields.KEY]

        if state_singleton.state[StateFields.ACTIVE]:
            if str(key) in state_singleton.macro_mapping:
                self.step_to_next()
            else:
                write_to_pipe(f"##MSG:Not in macro mapping for ({norm_file_path}, {line}).")
                gdb.write(f"Not in macro mapping for ({norm_file_path}, {line}).\n")
        else:
            write_to_pipe(f"##MSG:Macro stepping session is not active, you can't use macro_next.")
            gdb.write(f"Macro stepping session is not active, you can't use macro_next.\n")

    def step_to_next(self):
        state_singleton = StateSingleton.create()
        mapping = get_current_macro_mapping()
        if mapping is None:
            return

        if not state_singleton.state[StateFields.GET_OUT_OF_NESTED]:
            _execute_macro_line_instructions()

        definition_file_path, lines, instrs_dict = get_mapping_data(mapping)
        executed_line, instrs_dict = self._resolve_executed_line(instrs_dict)

        if state_singleton.state[StateFields.GET_OUT_OF_NESTED]:
            state_singleton.state[StateFields.GET_OUT_OF_NESTED] = False

        if executed_line is None:
            _handle_missing_executed_line(self, True)
            return

        state_singleton.state[StateFields.EXECUTED_LINE] = executed_line
        _advance_macro_state(executed_line, lines, instrs_dict, definition_file_path)

    def _resolve_executed_line(self, instrs_dict):
        offset = get_function_offset()
        instrs_dict = trim_first_key_until_zero(instrs_dict, True)
        executed_line = next((k for k, v in instrs_dict.items() if offset in v), None)
        return executed_line, instrs_dict


class MacroInstructions(gdb.Command):
    """Print disassembly for instructions of the current macro defintion line. Usage: macro_line_asm"""

    def __init__(self):
        super().__init__("macro_line_asm", gdb.COMMAND_USER)

    def invoke(self, argument, from_tty):
        ZERO = 0
        state_singleton = StateSingleton.create()
        if state_singleton.state[StateFields.ACTIVE]:
            func_start_addr = get_function_start()
            lines_out = []
            for i in state_singleton.state[StateFields.INSTRUCTIONS]:
                if i == ZERO:
                    continue
                else:
                    asm_line = disassemble_address(i, func_start_addr)
                    gdb.write(f"{asm_line}\n")
                    lines_out.append(asm_line)

            # Send all lines through the pipe so the extension can display them
            if lines_out:
                write_to_pipe("##ASM_BEGIN")
                for asm_line in lines_out:
                    write_to_pipe(f"##ASM:{asm_line}")
                write_to_pipe("##ASM_END")
        else:
            write_to_pipe(
                f"##MSG:Macro stepping session is not active, you can't use macro_line_asm."
            )
            gdb.write(f"Macro stepping session is not active, you can't use macro_line_asm.\n")


def stop_hook_to_save_last_cpp(event):
    global last_cpp
    current_file = get_source_file()
    if current_file is None:
        return

    # Check if header
    if current_file.endswith(HEADER_EXTENSIONS):
        last_cpp = find_last_cpp()


# Connect to stop events
gdb.events.stop.connect(stop_hook_to_save_last_cpp)


def find_matching_instruction(new_key, func_offset):
    state_singleton = StateSingleton.create()
    mapping = state_singleton.macro_mapping.get(new_key)
    if mapping is None:
        return None, None, None, None

    instructions = mapping.get("instructions", {})

    for idx, (line, offsets) in enumerate(instructions.items()):
        for offset in offsets:
            if func_offset == offset:
                return True, mapping, line, idx

    return False, None, None, None


def build_macro_key_and_offset():
    state_singleton = StateSingleton.create()
    new_key = build_macro_key(
        state_singleton.state[StateFields.FILE],
        state_singleton.state[StateFields.EXECUTED_LINES][1:],
    )

    func_offset = get_function_offset()

    return new_key, func_offset


def build_macro_key(file_path, executed_lines):
    return repr((file_path, *map(int, executed_lines)))


def handle_macro_match(new_key, mapping, line, idx):
    nested_chain = ast.literal_eval(new_key)
    exe_lines = list(nested_chain[1:])

    lines = mapping[MacroInfoFields.LINES]

    state_singleton = StateSingleton.create()
    state_singleton.set_state(
        {
            StateFields.ACTIVE: True,
            StateFields.EXECUTED_LINE: line,
            StateFields.EXECUTED_LINES: exe_lines,
            StateFields.LINE_INDEX: idx,
            StateFields.KEY: new_key,
        }
    )

    process_macro_instructions(mapping, line, lines)


# Keeping instructions only before barier 0 as in macro_next barier 0 is not interest us
def trim_first_key_until_zero(instrs_dict, until_zero=True):
    if not instrs_dict:
        return []

    first_key = next((k for k, v in instrs_dict.items() if v), None)
    result = dict(instrs_dict)
    addr_list = instrs_dict[first_key]
    ZERO = 0

    if ZERO in addr_list:
        idx = addr_list.index(ZERO)
        result[first_key] = addr_list[:idx]

    return result


def _execute_macro_line_instructions(is_step=False):
    state_singleton = StateSingleton.create()
    instructions = state_singleton.state[StateFields.INSTRUCTIONS]
    ZERO = 0

    if not instructions:
        return

    if ZERO in instructions:
        idx = instructions.index(ZERO)
        if is_step is False:
            instructions = instructions[:idx]
        else:
            instructions = instructions[idx + 1 :]

    # Executing instructions untill they exist in extracted mapping
    while True:
        gdb.execute("nexti")
        offset = get_function_offset()
        if offset not in instructions:
            break


def get_function_start():
    frame = gdb.selected_frame()  # Get current frame
    func = frame.function()  # Get function symbol(name)
    if func is None or func.value() is None:
        return None
    return int(func.value().address)  # Start address of function


def get_function_offset():
    func_start_addr = get_function_start()
    if func_start_addr is None:
        return None
    current_pc = int(gdb.parse_and_eval("$pc"))  # Get current PC
    offset = current_pc - func_start_addr
    return offset


def _get_macro_line_instructions(executed_line, lines, instrs_dict, definition_file_path):
    current_source_line = int(executed_line)
    state_singleton = StateSingleton.create()
    state_singleton.state[StateFields.LINE_INDEX] = lines.index(current_source_line)

    gdb.write("\n")

    for line in lines:
        source_code = get_source_line(definition_file_path, line)

        if int(line) == current_source_line:
            # Current macro line
            gdb.write(f">>> [{line}] {source_code}\n")
        else:
            # Other macro lines
            gdb.write(f"    [{line}] {source_code}\n")

    instrs = instrs_dict.get(str(current_source_line), [])
    write_to_pipe(f"##MACRO:{definition_file_path}:{current_source_line}")

    return instrs


def get_current_objfile():
    frame = gdb.selected_frame()
    if frame is None:
        return None

    symtab = frame.find_sal().symtab  # get symbol table for current source line
    if symtab is None:
        return None
    return symtab.objfile


def get_compiler_and_flags(objfile, obj_files):
    # If no object file was specified, use the first available one
    if objfile is None:
        objfile = next(iter(obj_files), None)

    obj_info = obj_files.get(objfile, {})
    compiler = obj_info.get("compiler")
    flags = obj_info.get("flags", [])
    source_files = obj_info.get("source_files", [])
    build_dir = obj_info.get("build_dir")
    return compiler, flags, source_files, build_dir


def _adapt_macro_mapping(full_path_breakpoint=None):
    if full_path_breakpoint is None:
        curr_project_file = get_source_file()
    else:
        curr_project_file = full_path_breakpoint

    global project_file, last_cpp
    # In this case project_file variable contains the previous file being debugged
    if project_file is None or curr_project_file != project_file:
        try:
            extractor = CompilerFlagsExtractor()
            project_dir = get_executable_directory()
            project_file = curr_project_file

            # When a macro is defined in a header file, the plugin identifies the corresponding translation unit by walking the call stack.
            # However, when the program has not yet started and no stack is available, it is not always possible to determine which translation unit includes
            # that header. In such cases, setting a breakpoint on a macro defined in a header file may fail because the correct source file cannot be resolved.
            if (
                project_file is not None
                and project_file.endswith(HEADER_EXTENSIONS)
                and last_cpp is not None
            ):
                project_file = last_cpp

            obj_file = get_current_objfile()
            obj_files = extractor.get_compilers_flags()

            compiler, flags, source_files, build_dir = get_compiler_and_flags(obj_file, obj_files)

            if compiler is None:
                print("File entry compile info does not found! May be has static library linked.")
                return

            collected_macro_info = collect_macro_info.get_collected_macro_info(
                project_dir, project_file, compiler, flags, source_files, build_dir, logger
            )
            load_macro_mapping(collected_macro_info)
            if project_file is not None and project_file.endswith(SOURCE_EXTENSIONS):
                last_cpp = project_file
        except subprocess.CalledProcessError as e:
            gdb.write(f"Script failed: {e}\n")
            return

        adapt_macro_line_addresses_matching()


class PrintArg(gdb.Command):
    """Print a variable passed as argument to macro or defined inside macro body. Usage: print VAR"""

    def __init__(self):
        super().__init__("print", gdb.COMMAND_USER)

    def invoke(self, argument, from_tty):
        try:
            var_name = argument.strip()
            state_singleton = StateSingleton.create()
            if state_singleton.state.get(StateFields.ACTIVE):
                key = build_macro_key(
                    state_singleton.state[StateFields.FILE],
                    state_singleton.state[StateFields.EXECUTED_LINES],
                )

                mapping = state_singleton.macro_mapping.get(key, {})
                args = mapping.get(MacroInfoFields.ARGS, {})

                if var_name in args:
                    real_var = args[var_name].strip()
                    val = gdb.parse_and_eval(real_var)
                    gdb.write(f"{val}\n")
                    return

            # Default: evaluate and print normally
            val = gdb.parse_and_eval(var_name)
            gdb.write(f"{val}\n")

        except Exception as e:
            gdb.write(f"[error] {e}\n")


# Extract and prepare macro-level instructions for the current macro line
def process_macro_instructions(mapping, line, lines):
    if mapping is None:
        return

    # Retrieve source file of macro definition and its precomputed instruction map
    definition_file_path = mapping[MacroInfoFields.FILE]
    instrs_dict = mapping[MacroInfoFields.INSTRUCTIONS]
    instrs = _get_macro_line_instructions(line, lines, instrs_dict, definition_file_path)

    state_singleton = StateSingleton.create()
    # Advance macro execution state (move to next macro line)
    state_singleton.state[StateFields.LINE_INDEX] += 1
    # Save current program counter to support nested macro transitions
    state_singleton.last_pc[0] = get_current_pc()
    # Store resolved instructions for the current macro step
    state_singleton.state[StateFields.INSTRUCTIONS] = instrs


class MacroBreakpoint(gdb.Breakpoint):
    def __init__(
        self, spec, address=None, file=None, line=None, idx=None, key=None, macro_break_line=0
    ):
        super().__init__(spec, gdb.BP_BREAKPOINT, internal=True)
        self.address = address
        self.file = file
        self.line = line
        self.idx = idx
        self.key = key
        self.macro_break_line = macro_break_line
        self.silent = False  # As in case of silent = True the process is not stopped

    def stop(self):
        state_singleton = StateSingleton.create()
        # Reset state when breakpoint is hit
        state_singleton.reset_state()
        state_singleton.step_stack.clear()

        # If macro name is given update break line with line which is hit firstly
        if self.macro_break_line != 0:
            self.line = self.macro_break_line

        # Case 1: when macro file and line is given
        if self.macro_break_line == 0:
            # REMOVE sibling breakpoints (same macro line), as several instructions may map to same line
            # and in all of them breakpoint is put, after hit remove all others put on that line
            self.remove_sibling_breakpoints()
        # Case 2: when macro file and macro name is given
        else:
            # REMOVE all instructions of macro as breakpoint is put on all instructions
            self.remove_all_breakpoints_of_macro()

        # Parse nested macro execution chain
        nested_chain = ast.literal_eval(self.key)
        # Extract source file where macro originates
        call_file = nested_chain[0]
        self.file = call_file
        exe_lines = list(nested_chain[1:])

        mapping = state_singleton.macro_mapping.get(self.key)
        if mapping is None:
            return False

        # Extract all source lines of the macro definition
        lines = mapping[MacroInfoFields.LINES]
        # Update internal macro execution state
        self.update_state(exe_lines)
        process_macro_instructions(mapping, self.line, lines)

        return True

    def remove_all_breakpoints_of_macro(self):
        for bp in gdb.breakpoints() or []:
            if not isinstance(bp, MacroBreakpoint):
                continue

            if bp is self:
                continue

            if bp.key == self.key:
                try:
                    bp.delete()
                except Exception:
                    pass

    def remove_sibling_breakpoints(self):
        for bp in gdb.breakpoints() or []:
            if not isinstance(bp, MacroBreakpoint):
                continue

            if bp is self:
                continue

            if bp.key == self.key and bp.idx == self.idx:
                try:
                    bp.delete()
                except Exception:
                    pass

    def update_state(self, exe_lines):
        state_singleton = StateSingleton.create()
        state_singleton.set_state(
            {
                StateFields.ACTIVE: True,
                StateFields.FILE: self.file,
                StateFields.EXECUTED_LINE: self.line,
                StateFields.EXECUTED_LINES: exe_lines,
                StateFields.LINE_INDEX: self.idx,
                StateFields.KEY: self.key,
                StateFields.CURR_MACRO_CALL_FILE: self.file,
            }
        )


def set_breakpoints_at_line(file, line_or_macro_name):
    matching_offsets = collect_matching_offsets(file, line_or_macro_name)
    if not matching_offsets:
        return

    # Convert relative addresses to absolute addresses to set breakpoints
    absolute = to_absolute_addresses(matching_offsets)
    set_breakpoints(absolute, file, line_or_macro_name)


def get_macro_entries(file):
    entries = []
    state_singleton = StateSingleton.create()
    for key, entry in state_singleton.macro_mapping.items():
        if entry.get(MacroInfoFields.FILE) != file:
            continue
        instructions = entry.get(MacroInfoFields.INSTRUCTIONS, {})
        entries.append((key, entry, instructions))
    return entries


def collect_matching_offsets(file, line_or_macro_name):
    # If macro name was provided -> search by macro name
    # Otherwise -> search by source line
    if not is_line(line_or_macro_name):
        return collect_offsets_by_macro_name(file, line_or_macro_name)
    return collect_offsets_by_line(file, line_or_macro_name)


def collect_offsets_by_line(file, line_number):
    # Find matching entries where:
    #   - file matches
    #   - requested line exists in instructions
    matching_offsets = []
    line_str = str(line_number)

    entries = get_macro_entries(file)

    for key, entry, instructions in entries:
        if line_str not in instructions:
            continue

        function_start = resolve_function_start(entry, file, line_number)
        if function_start is None:
            continue

        keys = list(instructions.keys())
        idx = keys.index(line_str)

        for addr in instructions[line_str]:
            # Line is already known for file+line breakpoints
            # For file+macro_name lookup, the line is resolved from the macro definition
            matching_offsets.append((addr, idx, key, function_start, 0))

    return matching_offsets


def collect_offsets_by_macro_name(file, macro_name):
    # Find matching entries where:
    #   - file matches
    #   - macro name matches
    matching_offsets = []

    entries = get_macro_entries(file)

    for key, entry, instructions in entries:
        if str(macro_name) != entry.get(MacroInfoFields.MACRO_NAME):
            continue

        function_start = resolve_function_start(entry, file, macro_name)
        if function_start is None:
            continue

        keys = list(instructions.keys())

        for line, addresses in instructions.items():
            idx = keys.index(line)

            for addr in addresses:
                matching_offsets.append((addr, idx, key, function_start, line))

    return matching_offsets


def resolve_function_start(entry, file, line_or_macro_name):
    # First try stored function name
    function_name = entry.get(MacroInfoFields.FUNCTION_NAME) or None

    # If missing, recover it from file + line info
    if function_name is None:
        function_name = get_function_name_from_file_line(file, line_or_macro_name)

        if function_name is None:
            return None

    # Return function start address
    return get_function_start_address(function_name)


def to_absolute_addresses(matching_offsets):
    absolute = []

    for addr, idx, key, function_start, macro_break_line in matching_offsets:
        if function_start == 0:
            continue
        if function_start:
            absolute_addr = function_start + int(addr)

        absolute.append((absolute_addr, idx, key, macro_break_line))

    return absolute


def set_breakpoints(absolute, file, line):
    existing_bps = gdb.breakpoints() or []

    for addr, idx, key, macro_break_line in absolute:
        addr_hex = hex(addr)

        # Skip creation if a breakpoint already exists at this address (prevents duplicate MacroBreakpoint instances for the same instruction address)
        already_exists = False
        for bp in existing_bps:
            if not isinstance(bp, MacroBreakpoint):
                continue

            if bp.address == addr_hex:
                already_exists = True
                break

        if already_exists:
            continue

        # create new breakpoint
        try:
            bp = MacroBreakpoint(
                f"*{addr_hex}",
                address=addr_hex,
                file=file,
                line=line,
                idx=idx,
                key=key,
                macro_break_line=macro_break_line,
            )

        except gdb.error as e:
            print(f"Failed to set breakpoint at {addr_hex}: {e}")


def get_function_name_from_file_line(file, line):
    try:
        result = gdb.execute(f"info line {file}:{line}", to_string=True)

        start = result.find("<")
        end = result.find(">")

        if start != -1 and end != -1 and end > start:
            function_name = result[start + 1 : end]
            return function_name

        print(f"No function found at {file}:{line}")
        return None

    except gdb.error as e:
        print(f"GDB error: {e}")
        return None


def get_function_start_address(function_name):
    if not function_name:
        print("No function name provided")
        return None

    try:
        address_output = gdb.execute(f"info address {function_name}", to_string=True)
        lines = address_output.splitlines()

        for line in lines:
            if function_name in line:
                parts = line.split()

                try:
                    function_start = int(parts[-1].strip("."), 16)
                    return function_start

                except (ValueError, IndexError):
                    print("Error parsing address from line:", line)
                    return None

        print(f"Error: Could not extract function start address for {function_name}.")
        return None

    except gdb.error as e:
        print(f"GDB error while resolving function start: {e}")
        return None


def try_restore_macro_state():
    found_instr = False

    # try to recover macro state from mapping
    new_key, func_offset = build_macro_key_and_offset()
    state_singleton = StateSingleton.create()
    for key, entry in state_singleton.macro_mapping.items():
        if key != new_key:
            continue

        found_instr, mapping, line, idx = find_matching_instruction(new_key, func_offset)
        if found_instr:
            handle_macro_match(new_key, mapping, line, idx)
            break

    if not found_instr:
        write_to_pipe("##MSG:macro stepping finished. Returning to original PC.")
        gdb.write("macro stepping finished. Returning to original PC.\n")
        state_singleton.reset_state()
        state_singleton.step_stack.clear()


def is_line(arg):
    try:
        int(arg)
        return True
    except (ValueError, TypeError):
        return False


pending_macro_breaks = []
start_bp = None


class MacroBreakpointCommand(gdb.Command):
    """Set a breakpoint inside a macro defintion, by source line or macro name. Usage: macro_break FILE LINE or macro_break FILE MACRO_NAME"""

    def __init__(self):
        super().__init__("macro_break", gdb.COMMAND_BREAKPOINTS)

    def invoke(self, argument, from_tty):
        args = self._parse_args(argument)
        if args is None:
            return

        file, line_or_macro_name, full_path = self._build_target(args)

        if self._program_is_running():
            self._install_runtime_breakpoint(full_path, file, line_or_macro_name)
            return

        self._queue_startup_breakpoint(full_path, file, line_or_macro_name)

    def _parse_args(self, argument):
        args = argument.strip().split()
        if len(args) != 2:
            print("Usage:")
            print("  macro_break FILE LINE")
            print("  macro_break FILE MACRO_NAME")
            return None
        return args

    def _build_target(self, args):
        file = args[0]
        line_or_macro_name = args[1]
        full_path = os.path.realpath(os.path.join(working_dir, file))
        return file, line_or_macro_name, full_path

    def _program_is_running(self):
        inferior = gdb.selected_inferior()
        return inferior.pid != 0 and inferior.is_valid() and len(inferior.threads()) > 0

    def _install_runtime_breakpoint(self, full_path, file, line_or_macro_name):
        state_singleton = StateSingleton.create()
        if not state_singleton.macro_mapping:
            _adapt_macro_mapping(full_path)

        set_breakpoints_at_line(full_path, line_or_macro_name)
        print(f"Breakpoint set at line {file}:{line_or_macro_name}")

    def _queue_startup_breakpoint(self, full_path, file, line_or_macro_name):
        global start_bp

        pending_macro_breaks.append((full_path, file, line_or_macro_name))
        print(f"Pending breakpoint: {file}:{line_or_macro_name}")

        if not start_bp:
            start_bp = MacroStartBreakpoint()


class MacroStartBreakpoint(gdb.Breakpoint):
    def __init__(self):
        super().__init__("_start", type=gdb.BP_BREAKPOINT, temporary=True, internal=True)
        self.silent = True

    def stop(self):
        global pending_macro_breaks

        # Install all requested macro breakpoints
        for full_path, file, line_or_macro_name in pending_macro_breaks:
            state_singleton = StateSingleton.create()

            if not state_singleton.macro_mapping:
                _adapt_macro_mapping(full_path)

            set_breakpoints_at_line(full_path, line_or_macro_name)

            print(f"Breakpoint set at line {file}:{line_or_macro_name}")

        if pending_macro_breaks:
            pending_macro_breaks.clear()

        return False


class MacroDeleteBreakpoint(gdb.Command):
    """Remove breakpoint(s) previously set with macro_break. Usage: macro_delete FILE LINE_OR_MACRO_NAME"""

    def __init__(self):
        super().__init__("macro_delete", gdb.COMMAND_BREAKPOINTS)

    def invoke(self, argument, from_tty):
        args = argument.strip().split()
        if len(args) != 2:
            print("Usage: macro_delete FILE LINE_OR_MACRO_NAME")
            return

        file = args[0]
        line_or_macro_name = args[1]
        full_path = os.path.realpath(os.path.join(working_dir, file))

        if not state_singleton.macro_mapping:
            _adapt_macro_mapping(full_path)

        # Mirror exact same resolution as set_breakpoints_at_line
        matching_offsets = collect_matching_offsets(full_path, line_or_macro_name)
        if not matching_offsets:
            write_to_pipe(
                f"##MSG:[macro_delete] no matching offsets for {file}:{line_or_macro_name}"
            )
            gdb.write(f"[macro_delete] no matching offsets for {file}:{line_or_macro_name}\n")
            return

        absolute = to_absolute_addresses(matching_offsets)
        delete_breakpoints(absolute)


def delete_breakpoints(absolute):
    existing_bps = gdb.breakpoints() or []
    deleted = 0

    for addr, idx, key, macro_break_line in absolute:
        addr_hex = hex(addr)

        for bp in existing_bps:
            if not isinstance(bp, MacroBreakpoint):
                continue

            if bp.address == addr_hex:
                try:
                    bp.delete()
                    deleted += 1
                except Exception as e:
                    gdb.write(f"[macro_delete error] {e}\n")

    gdb.write(f"[macro_delete] removed {deleted} breakpoint(s)\n")


# Register the command
MACRO_NEXT = MacroNext()
MACRO_STEP = MacroStep()
PRINT_ARG = PrintArg()
MACRO_INSTRUCTIONS = MacroInstructions()
MacroBreakpointCommand()
MacroDeleteBreakpoint()

cleanup_logger(logger=logger)
