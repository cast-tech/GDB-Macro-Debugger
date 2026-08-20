import os
import json
import shutil

from macro_info_extractor import MacroInfoExtractor
from clang_extra_tool_runner import ClangExtraToolRunner
from project_processing import ProjectProcessing

logger = None
compiler = None
flags = []
files = []
build_dir_path = None


def get_dirs(base_dir, project_dir, project_file):
    preprocessor_changer_dir = os.path.join(
        os.path.dirname(base_dir), "preprocessor_changer_plugin", "build"
    )
    macro_parser_dir = os.path.join(os.path.dirname(base_dir), "macro_parser_plugin", "build")
    preprocessed_directory = os.path.join(project_dir, "preprocessed")
    macro_infos_dir = os.path.join(project_dir, "macro_info")

    return (
        preprocessed_directory,
        macro_infos_dir,
        preprocessor_changer_dir,
        macro_parser_dir,
        project_dir,
        project_file,
    )


def process_info(
    preprocessed_directory,
    macro_infos_dir,
    preprocessor_changer_dir,
    macro_parser_dir,
    project_directory,
    project_file,
):

    clang_extra_tool_runner = ClangExtraToolRunner(
        project_directory, macro_parser_dir, flags, files, build_dir_path
    )
    log_files = clang_extra_tool_runner.clang_extra_tool_run(
        macro_infos_dir, project_file, logger=logger
    )

    macro_info = MacroInfoExtractor(log_files, build_dir_path, logger=logger)
    macro_info.handle_macro_info_data()
    macro_dict = macro_info.to_dict()

    processor = ProjectProcessing(
        project_directory,
        preprocessed_directory,
        macro_dict,
        project_file,
        compiler,
        flags,
        files,
        build_dir_path,
        logger=logger,
    )
    macro_dict = processor.preprocess_cpp_files(preprocessor_changer_dir, logger)

    for directory in (preprocessed_directory, macro_infos_dir):
        del_dir(directory)

    return json.dumps(macro_dict)


def get_collected_macro_info(
    project_dir, project_file, compiler_name, comp_flags, source_files, build_dir, log
):
    global logger, compiler, flags, files, build_dir_path
    logger = log
    compiler = compiler_name
    flags = comp_flags
    files = source_files
    build_dir_path = build_dir
    base_dir = os.path.dirname(os.path.realpath(__file__))
    return process_info(*get_dirs(base_dir, project_dir, project_file))


def del_dir(directory):
    if os.path.exists(directory):
        shutil.rmtree(directory)
