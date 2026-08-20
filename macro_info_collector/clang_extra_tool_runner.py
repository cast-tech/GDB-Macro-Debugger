import os
import subprocess
import shutil
import time

SOURCE_EXTENSIONS = (".c", ".cpp", ".cc", ".C", ".cc", ".cxx", ".c++", ".C++")


def rename_file(build_dir, output_dir, filename):
    old_path = os.path.join(build_dir, "macros.json")
    new_path = os.path.join(output_dir, os.path.splitext(os.path.basename(filename))[0] + ".json")
    os.rename(old_path, new_path)

    return new_path


class ClangExtraToolRunner:
    def __init__(self, project_dir, macro_parser_dir, flags, files, build_dir_path):
        self.project_dir = project_dir
        self.clang_extra_tool_exe = os.path.join(macro_parser_dir, "macroParser")
        self.flags = flags
        self.files = files
        self.build_dir = build_dir_path

    # Running clang macro_parser tool on all .cpp files and sending output to macro_info directory
    def clang_extra_tool_run(self, output_dir, project_file, test=False, logger=None):
        start_total = time.perf_counter()
        self._prepare_output_dir(output_dir)

        log_files = []
        if project_file.endswith(SOURCE_EXTENSIONS):
            cmd = self._build_command(project_file)
            self._log_command(cmd, logger)
            self._run_tool(cmd, project_file, logger)
            log_files.extend(self._collect_output(output_dir, project_file))

        self._log_total_time(project_file, start_total, logger)
        return log_files

    def _prepare_output_dir(self, output_dir):
        if os.path.exists(output_dir):
            shutil.rmtree(output_dir)

        os.makedirs(output_dir)
        os.chdir(output_dir)

    def _build_command(self, project_file):
        cmd = [self.clang_extra_tool_exe, project_file]
        # Join flags into a single string and append
        flags_string = " ".join(self.flags)
        cmd.append(f"--flags={flags_string}")
        return cmd

    def _log_command(self, cmd, logger):
        if logger is not None:
            logger.info("Running command: %s", " ".join(str(c) for c in cmd))

    def _run_tool(self, cmd, project_file, logger):
        # Time the clang extra tool execution
        start_tool = time.perf_counter()
        subprocess.run(
            cmd, cwd=self.build_dir, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=True
        )
        elapsed_tool = time.perf_counter() - start_tool

        if logger is not None:
            logger.info("clang_extra_tool: %s: %.6fs", os.path.basename(project_file), elapsed_tool)
        else:
            print(f"clang_extra_tool: {os.path.basename(project_file)}: {elapsed_tool:.6f}s")

    def _collect_output(self, output_dir, project_file):
        log_file = rename_file(self.build_dir, output_dir, project_file)
        return [log_file]

    def _log_total_time(self, project_file, start_total, logger):
        elapsed_total = time.perf_counter() - start_total
        if logger is not None:
            logger.info(
                "clang_extra_tool_run: %s: %.6fs", os.path.basename(project_file), elapsed_total
            )
        else:
            print(f"clang_extra_tool_run: {os.path.basename(project_file)}: {elapsed_total:.6f}s")
