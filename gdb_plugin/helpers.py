import gdb
import os
import json
from step_state import *

HEX_BASE = 16
SOURCE_EXTENSIONS = (".c", ".cpp", ".cc", ".C", ".cc", ".cxx", ".c++", ".C++")
HEADER_EXTENSIONS = (".h", ".hpp")


# Read and return the source code line from file
def get_source_line(file_path, line_num):
    try:
        with open(file_path) as f:
            lines = f.readlines()
            return lines[line_num - 1].strip()
    except Exception:
        return "Source line is unavailable"


# Disassemble one instruction at the given address
def disassemble_address(addr, func_start_addr):
    try:
        inst = gdb.execute(f"x/i {func_start_addr + addr}", to_string=True)
        return inst.strip()
    except gdb.error:
        return f"Error disassembling {func_start_addr + addr:#x}"


# Return the current program counter (PC)
def get_current_pc():
    try:
        frame = gdb.selected_frame()
        return frame.pc()
    except Exception:
        return None


# Return current source line and file
def get_current_line():
    try:
        sal = gdb.selected_frame().find_sal()
        return sal.line, sal.symtab.fullname()
    except Exception:
        return None, None


# Return the absolute, normalized path
def normalize_path(path):
    return os.path.normpath(path)


# Load macro line -> instruction mapping from a JSON file
def load_macro_mapping(json_path):
    state_singleton = StateSingleton.create()
    collected_macro_info = json.loads(json_path)
    state_singleton.macro_mapping.clear()
    state_singleton.macro_mapping = collected_macro_info


# Adjust addresses got from JSON (because we get from JSON addresses before run, which is different from addresses after running GDB)
def adapt_macro_line_addresses_matching():
    state_singleton = StateSingleton.create()
    for _, value in state_singleton.macro_mapping.items():
        line_instructions = value.get(MacroInfoFields.INSTRUCTIONS, {})
        for line, addr_list in line_instructions.items():
            new_addr_list = []
            zero_value = 0
            for addr in addr_list:
                if addr != zero_value:
                    addr = int(addr, HEX_BASE)

                new_addr_list.append(addr)
            line_instructions[line] = new_addr_list


def before_prompt_handler():
    state_singleton = StateSingleton.create()
    if not state_singleton.state[StateFields.ACTIVE]:
        return

    current_pc = get_current_pc()
    if current_pc is None:
        return

    if state_singleton.last_pc[0] is not None and current_pc != state_singleton.last_pc[0]:
        state_singleton.reset_state()

    state_singleton.last_pc[0] = current_pc


def get_source_file(frame=None):
    try:
        if frame is None:
            frame = gdb.selected_frame()
        if frame is None:
            return None
        sal = frame.find_sal()
        return sal.symtab.fullname() if sal.symtab else None
    except Exception:
        return None


# Walk up the call stack to find the nearest source file (.cpp, .cc, .cxx)
def find_last_cpp(frame=None):
    if frame is None:
        frame = gdb.selected_frame()
    while frame:
        file = get_source_file(frame)
        if file and file.endswith(SOURCE_EXTENSIONS):
            return file
        frame = frame.older()
    return None  # No source file found


def get_executable_directory():
    exec_file = gdb.current_progspace().filename
    if exec_file:
        return os.path.dirname(os.path.abspath(exec_file))
    return None
