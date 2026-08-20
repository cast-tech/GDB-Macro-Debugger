from enum import Enum
from functools import lru_cache


class StateFields(str, Enum):
    ACTIVE = "active"
    FILE = "file"
    LINE = "line"
    EXECUTED_LINE = "executed_line"
    EXECUTED_LINES = "executed_lines"
    LINE_INDEX = "line_index"
    INSTRUCTIONS = "instructions"
    KEY = "key"
    GET_OUT_OF_NESTED = "get_out_of_nested"
    CURR_MACRO_CALL_FILE = "curr_macro_call_file"


class MacroInfoFields(str, Enum):
    MACRO_NAME = "Macro Name"
    FILE = "file"
    LINES = "lines"
    INSTRUCTIONS = "instructions"
    ARGS = "args"
    NESTED = "nested"
    FUNCTION_NAME = "function name"


class StateSingleton:
    def __init__(self):
        self.state = {
            StateFields.ACTIVE: False,
            StateFields.FILE: None,
            StateFields.LINE: None,
            StateFields.EXECUTED_LINE: None,
            StateFields.EXECUTED_LINES: None,
            StateFields.LINE_INDEX: 0,
            StateFields.INSTRUCTIONS: None,
            StateFields.KEY: None,
            StateFields.GET_OUT_OF_NESTED: False,
            StateFields.CURR_MACRO_CALL_FILE: None,
        }

        self.step_stack = []
        self.macro_mapping = {}
        self.last_pc = [None]

    @staticmethod
    @lru_cache(maxsize=1)
    def create() -> "StateSingleton":
        return StateSingleton()

    def set_state(self, updates: dict):
        for key, value in updates.items():
            self.state[key] = value

    def reset_state(self):
        defaults = {
            StateFields.ACTIVE: False,
            StateFields.FILE: None,
            StateFields.LINE: None,
            StateFields.EXECUTED_LINE: None,
            StateFields.EXECUTED_LINES: None,
            StateFields.LINE_INDEX: 0,
            StateFields.INSTRUCTIONS: None,
            StateFields.KEY: None,
            StateFields.GET_OUT_OF_NESTED: False,
            StateFields.CURR_MACRO_CALL_FILE: None,
        }
        self.state.update(defaults)
