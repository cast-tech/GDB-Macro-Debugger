import json
import time
import os
from collections import defaultdict

from macro_info_collector_helpers import MacroDetailedInfoFields, MacroExpansionInfoFields


class JsonDataProcessor:
    def __init__(self, json_path, logger=None):
        self.logger = logger
        self.result = self.get_all_instances(json_path)

    def get_all_instances(self, json_path):
        # Time reading the JSON file
        start_read = time.perf_counter()
        with open(json_path, "r") as file:
            self.data = json.load(file)
        elapsed_read = time.perf_counter() - start_read
        if self.logger is not None:
            self.logger.info(
                "read_json: %s: %.6fs",
                os.path.basename(json_path) if hasattr(os.path, "path") else json_path,
                elapsed_read,
            )
        else:
            print(
                f"read_json: {os.path.basename(json_path) if hasattr(os.path,'path') else json_path}: {elapsed_read:.6f}s"
            )

        # Time processing of the JSON structure into instances
        start_process = time.perf_counter()

        def add_entry(result, entry, parent_name):
            result[entry[MacroDetailedInfoFields.NAME]].append(
                {
                    MacroDetailedInfoFields.FILE: entry[MacroDetailedInfoFields.FILE],
                    MacroDetailedInfoFields.EXPANSION_LINES: entry[
                        MacroDetailedInfoFields.EXPANSION_LINES
                    ],
                    MacroDetailedInfoFields.DEFINITION_END_LINE: entry[
                        MacroDetailedInfoFields.DEFINITION_END_LINE
                    ],
                    MacroDetailedInfoFields.DEFINITION_START_LINE: entry[
                        MacroDetailedInfoFields.DEFINITION_START_LINE
                    ],
                    MacroExpansionInfoFields.NESTED: parent_name,
                    MacroDetailedInfoFields.OUTER_MACRO: entry[MacroDetailedInfoFields.OUTER_MACRO],
                }
            )

            for nested_entry in entry.get(MacroDetailedInfoFields.NESTED_MACROS, []):
                add_entry(result, nested_entry, parent_name=entry[MacroDetailedInfoFields.NAME])

        final_result = []

        for entry in self.data:
            result = defaultdict(list)
            add_entry(result, entry, parent_name=None)
            final_result.append(result)

        elapsed_process = time.perf_counter() - start_process
        if self.logger is not None:
            self.logger.info(
                "process_macros: %s: %.6fs",
                os.path.basename(json_path) if hasattr(os.path, "path") else json_path,
                elapsed_process,
            )
        else:
            print(
                f"process_macros: {os.path.basename(json_path) if hasattr(os.path,'path') else json_path}: {elapsed_process:.6f}s"
            )

        return final_result

    def get_file_path(self, macro, i, index_of_same_macro_name):
        file_path = self.result[i][macro][index_of_same_macro_name][MacroDetailedInfoFields.FILE]
        return file_path

    def _get_macro_field(self, macro, i, index_of_same_macro_name, field, outer_macro=None):
        if outer_macro is None:
            return self.result[i][macro][index_of_same_macro_name][field]

        for mac in self.result[i][macro]:
            if mac[MacroDetailedInfoFields.OUTER_MACRO] == outer_macro:
                return mac[field]
        return None  # if not found

    def get_parent_macro(self, macro, i, index_of_same_macro_name, outer_macro=None):
        return self._get_macro_field(
            macro, i, index_of_same_macro_name, MacroDetailedInfoFields.NESTED, outer_macro
        )

    def get_expansion_lines(self, macro, i, index_of_same_macro_name, outer_macro=None):
        return self._get_macro_field(
            macro, i, index_of_same_macro_name, MacroDetailedInfoFields.EXPANSION_LINES, outer_macro
        )

    def get_start_end_lines(self, macro, i, index_of_same_macro_name):
        macro_info = self.result[i][macro][index_of_same_macro_name]
        start = macro_info[MacroDetailedInfoFields.DEFINITION_START_LINE]
        end = macro_info[MacroDetailedInfoFields.DEFINITION_END_LINE]
        return start, end
