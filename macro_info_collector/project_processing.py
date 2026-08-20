import os
import subprocess
import re
import ast
import shutil
from gdb_line_instructions_extractor import GdbLineInstructionsExtractor
import time
from macro_info_collector_helpers import MacroExpansionInfoFields, MacroInfoFields

ZERO_VALUE = 0


class ProjectProcessing:
    def __init__(
        self,
        project_dir,
        preprocessed_dir,
        macro_info,
        project_file,
        compiler,
        flags,
        files,
        build_dir_path,
        logger=None,
    ):
        self.compiler = compiler
        self.flags = flags
        self.files = files
        self.build_dir = build_dir_path
        self.project_dir = project_dir
        self.preprocessed_dir = preprocessed_dir
        self.cpp_file = project_file
        self.macro_info = macro_info
        self.exe = None
        self.save_rem_line_insts_start = []
        self.stack_prev_keys = []
        self.logger = logger

    def preprocess_cpp_files(self, macro_commenter_dir, logger):
        macro_commenter = os.path.join(macro_commenter_dir, "preprocessorChanger")
        if os.path.exists(self.preprocessed_dir):
            shutil.rmtree(self.preprocessed_dir)

        os.makedirs(self.preprocessed_dir)
        output_file = os.path.join(self.preprocessed_dir, f"{os.path.basename(self.cpp_file)}")

        cmd = [macro_commenter]

        # Add the input file
        cmd.append(self.cpp_file)

        # Add the output option
        cmd.append("-o")
        cmd.append(output_file)

        # Add the flags
        flags_string = " ".join(self.flags)
        cmd.append(f"--flags={flags_string}")

        if logger is not None:
            logger.info("Running command: %s", " ".join(map(str, cmd)))

        start_total = time.perf_counter()
        subprocess.run(
            cmd, cwd=self.build_dir, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=True
        )
        elapsed_total = time.perf_counter() - start_total
        if self.logger is not None:
            self.logger.info(
                "preprocess_cpp_files: %s: %.6fs", os.path.basename(self.cpp_file), elapsed_total
            )
        else:
            print(f"preprocess_cpp_files: {os.path.basename(self.cpp_file)}: {elapsed_total:.6f}s")

        return self.process_preprocessed_file(output_file)

    def process_preprocessed_file(self, output_file):
        self._remove_hash(output_file)
        self._compile_project(output_file)
        self._add_line_addresses_matching(output_file)

        if os.path.isfile(self.exe):
            os.remove(self.exe)

        return self._transform_dict()

    def _remove_hash(self, output_file):
        with open(output_file, "r", encoding="utf-8") as f:
            lines = f.readlines()

        removed_hash_lines = [
            f"// {line}" if line.lstrip().startswith("#") else line for line in lines
        ]

        with open(output_file, "w", encoding="utf-8") as f:
            f.writelines(removed_hash_lines)

    def _compile_project(self, output_file):
        exe = os.path.join(os.getcwd(), "preprocessed_exe")
        clang_exe = self.compiler

        if output_file:
            # (Debug) Build with clang
            # Start with the clang executable
            command = [clang_exe]

            # Add all flags
            command.extend(self.flags)

            # Add the output file
            command.append(output_file)

            # Add compilation options
            command += ["-c", "-o", exe]
            start_compile = time.perf_counter()
            subprocess.run(
                command,
                cwd=self.build_dir,
                stdout=subprocess.PIPE,
                stderr=subprocess.DEVNULL,
                check=True,
            )
            elapsed_compile = time.perf_counter() - start_compile
            if self.logger is not None:
                self.logger.info(
                    "compile_project: %s: %.6fs", os.path.basename(output_file), elapsed_compile
                )
            else:
                print(f"compile_project: {os.path.basename(output_file)}: {elapsed_compile:.6f}s")
            self.exe = exe

    def _add_corresponding_addresses_of_macro_lines(
        self,
        addresses,
        func_name,
        key,
        prev_line,
        line,
        current_token_usage_line,
        prev_token_usage_line,
        prev_token_line,
        macro_definition_filename,
        prev_macro_definition_filename,
    ):
        self._ensure_function_name(key, func_name)
        self._ensure_line_address_matching_dict(key)

        expansion_file, expansion_line = self._get_expansion_file_and_line(key)
        prev_expansion_file = self._get_prev_expansion_file()

        self._handle_tokens_before_in_same_line_of_call(
            expansion_file,
            expansion_line,
            prev_token_usage_line,
            prev_macro_definition_filename,
            func_name,
        )

        current_token_usage_line_int = int(current_token_usage_line)

        self._record_current_line_or_merge_into_prev(
            key,
            addresses,
            func_name,
            line,
            prev_line,
            current_token_usage_line,
            current_token_usage_line_int,
            prev_token_line,
            prev_expansion_file,
            macro_definition_filename,
        )

        self._propagate_to_nested_parent(
            key,
            addresses,
            func_name,
            line,
            expansion_file,
            expansion_line,
            prev_expansion_file,
            prev_token_line,
            current_token_usage_line_int,
            macro_definition_filename,
        )

    def _ensure_function_name(self, key, func_name):
        if (
            self.macro_info[str(key)].get(MacroExpansionInfoFields.FUNCTION_NAME) is None
            and key
            and func_name
        ):
            self.macro_info[str(key)][MacroExpansionInfoFields.FUNCTION_NAME] = func_name

    def _ensure_line_address_matching_dict(self, key):
        if MacroExpansionInfoFields.LINE_ADDRESS_MATCHING not in self.macro_info[str(key)]:
            self.macro_info[str(key)][MacroExpansionInfoFields.LINE_ADDRESS_MATCHING] = {}

    def _get_expansion_file_and_line(self, key):
        expansion_file, expansion_line, *_ = ast.literal_eval(str(key))
        return expansion_file, expansion_line

    def _get_prev_expansion_file(self):
        if self.stack_prev_keys:
            return ast.literal_eval(str(self.stack_prev_keys[-1]))[0]
        return None

    def _handle_tokens_before_in_same_line_of_call(
        self,
        expansion_file,
        expansion_line,
        prev_token_usage_line,
        prev_macro_definition_filename,
        func_name,
    ):
        # case when in same line of macro call there is also another tokens before exact macro call,
        # so as the before tokens are already added to previous macro call's line address matching it is deleted
        # from there and keeped, also current called macro defintion file must be same as previous macro defintion file
        if not (
            prev_token_usage_line
            and expansion_line == int(prev_token_usage_line)
            and expansion_file == prev_macro_definition_filename
        ):
            return

        inner_dict = self.macro_info[str(self.stack_prev_keys[-1])].get(
            MacroExpansionInfoFields.LINE_ADDRESS_MATCHING, {}
        )
        self._ensure_function_name(self.stack_prev_keys[-1], func_name)

        if inner_dict:
            last_key = next(reversed(inner_dict))  # get the last inserted key
            # save its instructions, intending later to add in the inner macro line address matching after barier 0
            self.save_rem_line_insts_start = inner_dict[last_key]
            del inner_dict[last_key]  # we delete it from line address matching of outer macro

    def _record_current_line_or_merge_into_prev(
        self,
        key,
        addresses,
        func_name,
        line,
        prev_line,
        current_token_usage_line,
        current_token_usage_line_int,
        prev_token_line,
        prev_expansion_file,
        macro_definition_filename,
    ):
        # case when the current line must be added to line matching, this condition is true, when we are inspecting
        # line which is not line of tokens that are after prev nested macro call in same line , and if call file of
        # prev nested macro(prev_expansion_file) and after tokens are in same file(macro_definition_filename)
        if current_token_usage_line and (
            (
                prev_token_line != current_token_usage_line_int
                and prev_expansion_file == macro_definition_filename
            )
            or (macro_definition_filename != prev_expansion_file)
        ):
            self.macro_info[str(key)][MacroExpansionInfoFields.LINE_ADDRESS_MATCHING][
                line
            ] = addresses
            self._ensure_function_name(key, func_name)

        elif (  # case when getting out of inner macro call and tokens after it are in same file
            # (macro_definition_filename) as macro call file(prev_expsnion_file), so if there is tokens after it
            # there is no need to add them to line matching it is saved to be added later
            current_token_usage_line
            and prev_expansion_file == macro_definition_filename
            and prev_token_line == current_token_usage_line_int
        ):
            line_dict = self.macro_info[str(self.stack_prev_keys[-1])][
                MacroExpansionInfoFields.LINE_ADDRESS_MATCHING
            ]
            # here we have instructions of tokens in same line after inner macro call
            if addresses and prev_line in line_dict:
                # Prepare instrs depending on ZERO_VALUE presence
                instrs = (
                    [ZERO_VALUE]
                    if ZERO_VALUE
                    not in self.macro_info[str(self.stack_prev_keys[-1])][
                        MacroExpansionInfoFields.LINE_ADDRESS_MATCHING
                    ][prev_line]
                    else []
                )
                instrs += addresses
                # Update macro_info
                self.macro_info[str(self.stack_prev_keys[-1])][
                    MacroExpansionInfoFields.LINE_ADDRESS_MATCHING
                ][prev_line] += instrs

                self._ensure_function_name(self.stack_prev_keys[-1], func_name)

    def _propagate_to_nested_parent(
        self,
        key,
        addresses,
        func_name,
        line,
        expansion_file,
        expansion_line,
        prev_expansion_file,
        prev_token_line,
        current_token_usage_line_int,
        macro_definition_filename,
    ):
        if not self.stack_prev_keys:
            return

        prev_key = self.find_prev_key_for_nested(key)

        # Addition of macro call line which is inside another macro to outer macro's line matching
        if (
            prev_key
            and expansion_file == prev_expansion_file
            and prev_token_line > expansion_line
            and prev_token_line > current_token_usage_line_int
            and macro_definition_filename == prev_expansion_file
        ):  # case when current macro call file is same as previous macro call file and also current macro epansion
            # token file is same as previous macro's call file
            self._handle_prev_key(prev_key, key, line, addresses, func_name)
        elif (  # case when current macro call file is not same as previous macro's call file
            prev_key
            and (expansion_file != prev_expansion_file)
            and not (
                macro_definition_filename == prev_expansion_file
                and current_token_usage_line_int == prev_token_line
            )  # after and condtion makes sure that we do not
            # take case when we are getting out of nested macro
        ):
            self._handle_prev_key(prev_key, key, line, addresses, func_name)
        elif (  # case when current macro call file is same as previous macro's call file and previous macro's call
            # file is not same as current macro expanded token location file (macro_definition_filename)
            prev_key
            and expansion_file == prev_expansion_file
            and prev_token_line > expansion_line
            and macro_definition_filename != prev_expansion_file
        ):
            self._handle_prev_key(prev_key, key, line, addresses, func_name)

    def _macro_call_file_nested_line_chain_exist(self, key):
        if str(key) not in self.macro_info:
            # key does not exist
            return False
        return True

    def _add_instrs_to_macro_info(self, target_key, line, func_name):
        if self.save_rem_line_insts_start:
            instrs = [ZERO_VALUE] + self.save_rem_line_insts_start
            self.macro_info[str(target_key)][MacroExpansionInfoFields.LINE_ADDRESS_MATCHING][
                line
            ] += instrs

            if (
                self.macro_info[str(target_key)].get(MacroExpansionInfoFields.FUNCTION_NAME) is None
                and target_key
                and func_name
            ):
                self.macro_info[str(target_key)][MacroExpansionInfoFields.FUNCTION_NAME] = func_name

            self.save_rem_line_insts_start = []

    def _handle_prev_key(self, prev_key, key, line, addresses, func_name):
        self.macro_info[str(prev_key)][MacroExpansionInfoFields.LINE_ADDRESS_MATCHING][
            line
        ] = addresses

        if (
            self.macro_info[str(prev_key)].get(MacroExpansionInfoFields.FUNCTION_NAME) is None
            and prev_key
            and func_name
        ):
            self.macro_info[str(prev_key)][MacroExpansionInfoFields.FUNCTION_NAME] = func_name

        self._add_instrs_to_macro_info(key, line, func_name)

    # Finds the previous key in the stack that has a nesting level exactly one less than the current key
    def find_prev_key_for_nested(self, key):
        while self.stack_prev_keys:
            prev_key = self.stack_prev_keys[-1]
            count_prev_nested = len(prev_key) - 1
            count_curr_nested = len(key) - 1

            if count_curr_nested == count_prev_nested + 1:
                return prev_key

            # remove invalid previous key
            self.stack_prev_keys.pop()
        return None

    def _find_macro_info_comments(self, file, process_line):
        comment_pattern = re.compile(
            r"^\s*//?\s*#line\s+"  # optional leading spaces + // + #line
            r"((?:\d+\s+)*\d+)\s+"  # group(1): numbers before first file
            r'("?)([^"]+?)\2'  # group(3): first filename
            r"(?:\s+(\d+))?"  # group(4): optional number after first file
            r'(?:\s+"?([^"\s]+)"?)?'  # group(5): optional last filename
            r"\s*$"
        )

        comment_pattern_match = comment_pattern.match(process_line)
        if not comment_pattern_match:
            return None, None, None

        nums_str = comment_pattern_match.group(1)  # e.g. "15 21"
        filename = os.path.normpath(comment_pattern_match.group(3))  # "macro.cpp"
        current_token_usage_line = comment_pattern_match.group(4)
        last_filename = comment_pattern_match.group(5)
        nums = tuple(map(int, nums_str.split()))
        key = (filename, *nums)
        return key, current_token_usage_line, last_filename

    def _add_line_addresses_matching(self, output_file):
        prev_token_usage_line = 0
        prev_token_line = 0
        prev_line = 0
        prev_macro_definition_filename = None
        keys = set()

        macro_lines = self._get_macro_lines(output_file)
        gdb_info = GdbLineInstructionsExtractor(
            self.exe, output_file, macro_lines, logger=self.logger
        )
        all_line_instructions = gdb_info.get_all_line_instructions()

        with open(output_file, "r") as f:
            lines = f.readlines()

        i = 0
        while i < len(lines) - 1:
            key, current_token_usage_line, macro_definition_filename = (
                self._find_macro_info_comments(output_file, lines[i])
            )
            match_start = re.search(r"#start(\d+)", lines[i])
            match_end = re.search(r"#end.*", lines[i])

            if match_start or match_end:
                i += 1
                continue

            if key:
                line = i + 2

                if self._macro_call_file_nested_line_chain_exist(key):
                    addresses = [addr for addr, _ in all_line_instructions[line]]
                    addresses_func_names = all_line_instructions[line]
                    func_name = addresses_func_names[0][1] if addresses_func_names else None

                    self._add_corresponding_addresses_of_macro_lines(
                        addresses,
                        func_name,
                        key,
                        prev_line,
                        line,
                        current_token_usage_line,
                        prev_token_usage_line,
                        prev_token_line,
                        macro_definition_filename,
                        prev_macro_definition_filename,
                    )

                    keys.add(str(key))
                    self.stack_prev_keys.append(key)
                    prev_line = line
                    prev_macro_definition_filename = macro_definition_filename
                    prev_token_line = key[1] if len(key) > 1 else 0
                    prev_token_usage_line = current_token_usage_line

                    match_end = re.search(r"#end.*", lines[i + 1])
                    if not match_end:
                        i += 1
            else:
                prev_token_usage_line = 0
                prev_token_line = 0
                self.stack_prev_keys = []
                prev_line = 0
                prev_macro_definition_filename = None
            i += 1

        self._adapt_source_and_preprocessed_line_matching(keys)
        return self.macro_info

    def _get_macro_lines(self, project_file):
        line_nums = []

        with open(project_file, "r") as f:
            lines = f.readlines()

        i = 0
        while i < len(lines) - 1:
            key, _, _ = self._find_macro_info_comments(project_file, lines[i])
            match_start = re.search(r"#start(\d+)", lines[i])
            match_end = re.search(r"#end.*", lines[i])

            if match_start or match_end:
                i += 1
                continue

            if key:
                line = i + 2
                line_nums.append(line)

                match_end = re.search(r"#end.*", lines[i + 1])
                if not match_end:
                    i += 1

            i += 1

        return line_nums

    def _adapt_source_and_preprocessed_line_matching(self, keys):
        for key in keys:
            match_list = self.macro_info[key][MacroExpansionInfoFields.SOURCE_DEF_LINES]
            line_matching_list = self.macro_info[key][
                MacroExpansionInfoFields.LINE_ADDRESS_MATCHING
            ]

            start_index = len(match_list) - len(line_matching_list)
            j = 0
            line_matching_list_keys = list(line_matching_list.keys())
            for i, (k, v) in enumerate(match_list.items()):
                if i >= start_index and v == 0:
                    match_list[k] = line_matching_list_keys[j]
                    j += 1

    def _setting_nested_macro_instructions(self, macro_info, key, result, nested):
        # Try to get macros in which macro with given key is nested
        # file, line_number, base_parent_line = eval(key)  # turn "('file.cpp', 18, 25)" into tuple
        keys = [key for key in result if result[key][MacroInfoFields.MACRO_NAME] == nested]
        _, line_number, *key_rest = eval(key)

        for k in keys:
            _, *k_rest = eval(k)
            if key_rest == k_rest:
                insts = result[k].get(MacroInfoFields.INSTRUCTIONS, {})

                if line_number in insts:
                    # see test tests/macro_in_macro_conditional_logic
                    # for the macro call line in macro all instructions of inner macro call is takens plus all
                    # instructions after barier 0, as that instructions are also instructions of tokens of that
                    # inner macro call line
                    all_instrs = [
                        addr
                        for addrs in macro_info[MacroInfoFields.INSTRUCTIONS].values()
                        for addr in addrs
                        if addr != ZERO_VALUE
                    ]

                    insts[line_number] = sorted(all_instrs)

    def _transform_dict(self):
        result = {}

        for key, value in self.macro_info.items():
            source_def_lines_map = value.get(MacroExpansionInfoFields.SOURCE_DEF_LINES, {})
            line_addresss_matching_map = value.get(
                MacroExpansionInfoFields.LINE_ADDRESS_MATCHING, {}
            )
            lines = list(map(int, source_def_lines_map.keys()))

            args = value.get(MacroExpansionInfoFields.ARGUMENTS, {})
            nested = value.get(MacroInfoFields.NESTED, {})
            macro_name = value.get(MacroInfoFields.MACRO_NAME, {})
            file = os.path.normpath(value.get(MacroInfoFields.FILE, {}))
            function_name = value.get(MacroExpansionInfoFields.FUNCTION_NAME, {})

            instructions = {}
            for line_str, preprocessed_line in source_def_lines_map.items():
                instructions[int(line_str)] = line_addresss_matching_map.get(preprocessed_line, [])

            macro_info = {
                MacroInfoFields.MACRO_NAME: macro_name,
                MacroInfoFields.FILE: file,
                MacroInfoFields.FUNCTION_NAME: function_name,
                MacroInfoFields.LINES: lines,
                MacroInfoFields.INSTRUCTIONS: instructions,
                MacroInfoFields.ARGS: args,
                MacroInfoFields.NESTED: nested,
            }

            result[key] = macro_info

        for key in reversed(result.keys()):
            result_macro_info = result[key]

            if result_macro_info.get(MacroInfoFields.NESTED):
                self._setting_nested_macro_instructions(
                    result_macro_info, key, result, result_macro_info[MacroInfoFields.NESTED]
                )

        return result
