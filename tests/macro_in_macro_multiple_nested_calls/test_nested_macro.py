# RUN: %{python} %s
import os
import sys
import json

macro_info_collector_path = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.append(macro_info_collector_path)
import test_nested_macros

cur_path = os.path.abspath(__file__)
project_path = os.path.join(os.path.dirname(cur_path), "project")
project_file = os.path.join(project_path, "macro.cpp")

test_nested_macros.collect_macro_info(project_path, project_file)

with open(os.path.join(project_path, "macro_info/macro.json")) as f:
    collected_macro_info = json.load(f)

expected_structure = [
    {
        "name": "NESTED_CALL_4",
        "nested": [
            {
                "name": "NESTED_CALL_4_L1",
                "nested": [
                    {
                        "name": "NESTED_CALL_4_L2",
                        "nested": [
                            {
                                "name": "NESTED_CALL_4_L3",
                                "nested": [
                                    {
                                        "name": "NESTED_CALL_4_BASE",
                                        "nested": []
                                    }
                                ]
                            }
                        ]
                    }
                ]
            }
        ]
    }
]

# Run test
for macro, expected in zip(collected_macro_info, expected_structure):
    assert test_nested_macros.check_nested_macros(macro, expected["name"], expected["nested"]), "Nested macro test failed"

test_nested_macros.del_dir(project_path)
