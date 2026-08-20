import os
import sys
import lit.formats

# name: The name of this test suite.
config.name = 'TESTS'
lit_config.parallelism_groups["serial"] = 1

# testFormat: The test format to use to interpret tests.
config.test_format = lit.formats.ShTest(execute_external=True)

# suffixes: A list of file extensions to treat as test files.
config.suffixes = ['.test', '.py']
config.excludes = ['__init__.py', 'lit.cfg.py', 'test_macro_locals.py', 'test_nested_macros.py', 'test_print.py', 'cpuinfo',]

# test_source_root: The root path where tests are located.
config.test_source_root = os.path.dirname(__file__)
config.test_exec_root = config.test_source_root
config.substitutions.append(('%{python}', sys.executable))


