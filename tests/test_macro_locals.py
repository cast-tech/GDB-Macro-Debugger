import gdb 

step_states = []

def save_step():
    frame = gdb.selected_frame()
    block = frame.block()
    vars_state = {}

    while block:
        for symbol in block:
            if symbol.is_variable or symbol.is_argument:
                try:
                    val = symbol.value(frame)
                    vars_state[symbol.name] = str(val)
                except:
                    vars_state[symbol.name] = "<unavailable>"
        block = block.superblock

    step_states.append(vars_state)
    gdb.write("Variable states:\n")
    for k, v in vars_state.items():
        gdb.write(f"  {k} = {v}\n")
