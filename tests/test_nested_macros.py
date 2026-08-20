import os
import json
import sys
import shutil

debugger_improvement_path = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.append(debugger_improvement_path)

sys.path.append(os.path.abspath(os.path.join(os.path.dirname(os.path.dirname(__file__)), "macro_info_collector")))
from clang_extra_tool_runner import ClangExtraToolRunner
from macro_info_extractor import MacroInfoExtractor
from project_processing import ProjectProcessing

def check_nested_macros(macro_json, expected_name, expected_nested_names):
    if macro_json.get("name") != expected_name:
        return False
    
    nested = macro_json.get("nested_macros", [])
    if len(nested) != len(expected_nested_names):
        return False
    
    for nested_macro, expected in zip(nested, expected_nested_names):
        if not check_nested_macros(nested_macro, expected["name"], expected.get("nested", [])):
            return False
    
    return True

def get_dirs(base_dir, project_dir, project_file):
    macro_infos_dir = os.path.join(project_dir, "macro_info") 
    macro_parser_dir = os.path.join(os.path.dirname(base_dir), "macro_parser_plugin/build") 

    return macro_infos_dir, macro_parser_dir, project_dir, project_file

def process_info(macro_infos_dir, macro_parser_dir, project_directory, project_file):
    clang_extra_tool_runner = ClangExtraToolRunner(project_directory, macro_parser_dir, ["-g3", "-frecord-command-line"], project_file, project_directory)
    log_files = clang_extra_tool_runner.clang_extra_tool_run(macro_infos_dir, project_file)

def del_dir(project_dir):
    macro_infos_dir = os.path.join(project_dir, "macro_info") 
    if os.path.exists(macro_infos_dir):
        shutil.rmtree(macro_infos_dir)

def collect_macro_info(project_dir, project_file):
    base_dir = os.path.dirname(os.path.realpath(__file__))
    process_info(*get_dirs(base_dir, project_dir, project_file))

