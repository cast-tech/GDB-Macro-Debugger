from dataclasses import dataclass
from enum import Enum


class MacroDetailedInfoFields(str, Enum):
    NAME = "name"
    PARENT = "Parent Macro Name"
    OUTER_MACRO = "Outer Macro Name"
    FILE = "file"
    LINE = "line"
    EXPANSION_LINES = "expansion_lines"
    DEFINITION_END_LINE = "definition_end_line"
    DEFINITION_START_LINE = "definition_start_line"
    ARGUMENT_MAPPING = "argument_mapping"
    NESTED = "nested"
    NESTED_MACROS = "nested_macros"


class MacroDefinitionInfoFields(str, Enum):
    FILE = "file"
    START = "start"
    END = "end"


class MacroExpansionInfoFields(str, Enum):
    MACRO_NAME = "Macro Name"
    FILE = "file"
    SOURCE_DEF_LINES = "Source definition lines"
    LINE_ADDRESS_MATCHING = "Line address matching"
    ARGUMENTS = "Arguments"
    NESTED = "nested"
    FUNCTION_NAME = "function name"


class MacroInfoFields(str, Enum):
    MACRO_NAME = "Macro Name"
    LINES = "lines"
    INSTRUCTIONS = "instructions"
    ARGS = "args"
    NESTED = "nested"
    FILE = "file"
    FUNCTION_NAME = "function name"
