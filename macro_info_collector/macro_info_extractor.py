import json
import os

from json_data_processsor import JsonDataProcessor
from macro_info_collector_helpers import (
    MacroDetailedInfoFields,
    MacroExpansionInfoFields,
    MacroDefinitionInfoFields,
)


class MacroInfoExtractor:
    def __init__(self, log_files, build_dir, logger=None):
        self.log_files = log_files
        self.logger = logger
        self.macro_definitions = {}  # macro_name -> {file, start, end}
        self.macro_expansions = (
            {}
        )  # (file, expansion_line) -> { Macro Name, Source definition lines}
        self.file = None
        self.outermost_call_number = 0
        self.index_of_same_macro_name = 0
        self.most_outer_macro_name = None
        self.build_dir = build_dir

    def handle_macro_info_data(self):
        for log_file in self.log_files:
            processor = JsonDataProcessor(log_file, logger=self.logger)

            all_macros = processor.result
            for outermost_call_num, macros in enumerate(all_macros):
                self.outermost_call_number = outermost_call_num
                self._process_all_macros(macros, processor)

    def _process_all_macros(self, all_macros, processor):
        for macro, values in all_macros.items():
            for i, _ in enumerate(values):
                self.index_of_same_macro_name = i
                self._process_macro(macro, all_macros, processor)

    def _process_macro(self, macro, all_macros, processor):
        file_path = processor.get_file_path(
            macro, self.outermost_call_number, self.index_of_same_macro_name
        )
        start, end = processor.get_start_end_lines(
            macro, self.outermost_call_number, self.index_of_same_macro_name
        )
        self.file = file_path
        self._add_macro_start_end_line(macro, start, end)

        expansion_lines = processor.get_expansion_lines(
            macro, self.outermost_call_number, self.index_of_same_macro_name
        )
        results, args = self._collect_expansion_args(expansion_lines)
        parent_macro = processor.get_parent_macro(
            macro, self.outermost_call_number, self.index_of_same_macro_name
        )

        if parent_macro:
            self._handle_parent_macros(macro, all_macros, processor, results, args, parent_macro)
        else:
            self._handle_no_parent_macro(macro, results, args, parent_macro)

    def _collect_expansion_args(self, expansion_lines):
        return tuple(zip(*(((exp_line["line"],), exp_line) for exp_line in expansion_lines)))

    def _handle_no_parent_macro(self, macro, results, args, parent_macro):
        for idx, exp_line in enumerate(results):
            if args:
                idx %= len(args)
            self.most_outer_macro_name = macro
            self._add_macro_expansion_line(macro, args[idx], parent_macro, exp_line)

    def _handle_parent_macros(self, macro, all_macros, processor, results, args, parent_macro):
        last_parent = parent_macro

        while parent_macro is not None and parent_macro in all_macros:
            parent_lines = processor.get_expansion_lines(
                parent_macro,
                self.outermost_call_number,
                self.index_of_same_macro_name,
                self.most_outer_macro_name,
            )

            parent_macro_exist = processor.get_parent_macro(
                parent_macro,
                self.outermost_call_number,
                self.index_of_same_macro_name,
                self.most_outer_macro_name,
            )

            results = self._expand_with_parent(
                macro, results, args, parent_lines, parent_macro_exist, last_parent
            )
            parent_macro = processor.get_parent_macro(
                parent_macro,
                self.outermost_call_number,
                self.index_of_same_macro_name,
                self.most_outer_macro_name,
            )

    def _expand_with_parent(
        self, macro, results, args, parent_lines, parent_macro_exist, last_parent
    ):
        new_results = []
        i = 0
        j = 1
        size = len(results) / len(parent_lines)

        for idx, exp_line in enumerate(results):
            while idx >= size * j:
                i += 1
                j += 1

            parent_line = parent_lines[i]["line"]
            new_exp_line = (*exp_line, parent_line)
            new_results.append(new_exp_line)

            if args:
                idx %= len(args)

            if parent_macro_exist is None:
                self._add_macro_expansion_line(macro, args[idx], last_parent, new_exp_line)

        return new_results

    def _add_macro_start_end_line(self, macro_name, start, end):
        self.macro_definitions[macro_name] = {
            MacroDefinitionInfoFields.FILE: self.file,
            MacroDefinitionInfoFields.START: start,
            MacroDefinitionInfoFields.END: end,
        }

    def _add_macro_expansion_line(self, macro_name, expansion_line, parent_macro, key_tup):
        def_info = self.macro_definitions.get(macro_name)
        file_path = os.path.normpath(expansion_line[MacroDetailedInfoFields.FILE])

        key = (file_path, *key_tup)
        file_path_defined = os.path.normpath(def_info[MacroDefinitionInfoFields.FILE])

        line_info = {
            line: 0
            for line in range(
                def_info[MacroDefinitionInfoFields.START],
                def_info[MacroDefinitionInfoFields.END] + 1,
            )
        }

        self.macro_expansions[str(key)] = {
            MacroExpansionInfoFields.MACRO_NAME: macro_name,
            MacroExpansionInfoFields.FILE: file_path_defined,
            MacroExpansionInfoFields.SOURCE_DEF_LINES: line_info,
            MacroExpansionInfoFields.ARGUMENTS: expansion_line[
                MacroDetailedInfoFields.ARGUMENT_MAPPING
            ],
            MacroExpansionInfoFields.NESTED: parent_macro,
        }

    def to_json(self):
        return json.dumps(self._prepare_out(), indent=2)

    def to_dict(self):
        return self._prepare_out()

    def _prepare_out(self):
        return {str(key): value for key, value in self.macro_expansions.items()}
