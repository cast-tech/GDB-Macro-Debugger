import gdb

def print_test(varname):
    try:
        output = gdb.execute(f"print {varname}", to_string=True)
        gdb.write(f"Print:  {output}\n")
    except Exception as e:
        gdb.write(f"[print_test] Failed: {e}\n")
