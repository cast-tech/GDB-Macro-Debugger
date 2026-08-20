# GDB-Macro-Debugger
GDB plugin for interactive debugging of C/C++ macros with function-like capabilities.

## Clone the Repository

```bash
git clone <repository_url>
cd debugger-improvement
```

## Build the Docker Image (Optional)

```bash
docker build -t image-name .
```

##  Run a Container from the Image
Starts a new container from `image-name` and makes your current working directory ($PWD), which is the cloned repository, available inside it.

```bash
docker run -it -v "$PWD":"/$(basename "$PWD")" image-name  /bin/bash
```

## How to build 

Install required dependencies (in case of a Docker container, they are already installed):

```bash
/path/to/debugger-improvement/scripts/install_deps.sh
```

Then build:

```bash
/path/to/debugger-improvement/scripts/build.sh
```

## How to use 

1. Create a file with macros

Write your C or C++ file that contains macros you want to debug. For example, create a file named `macro.cpp`.

```bash
// macro.cpp
#include <iostream>

#define PRINT_DOUBLE(a)        \
    do {                       \
        int b = (a);           \
        std::cout << 2 * b;    \
    } while (0)

int main() {
    int x = 7;
    PRINT_DOUBLE(x + 5);  // prints 24 because (7 + 5)*2 = 24
}
```

2. Compile with debug symbols and embedded flags
   Compile the file with debug symbols and include the compilation flags in the binary
   (use -frecord-command-line for Clang or -frecord-gcc-switches for GCC).
```bash
clang++ -g3 -frecord-command-line /path/to/macro.cpp -o binary_path
```

3. Run GDB with the macro debugger plugin

```bash
gdb -x /path/to/debugger-improvement/gdb_plugin/gdb.py binary_path
```

### Commands
 
#### `macro_step`
 
Continue execution into the called macro and stop at the first executing source line of its definition. This command must be used at a macro call site. For nested macro calls, execution enters the nested macro body and stops at its first executing source line.

```
(gdb) macro_step
```
 
#### `macro_next`

Continue to the next source macro defintion line in the current (innermost) stack frame. Macro calls that appear within the line of code are executed without entering.
 
```
(gdb) macro_next
```
 
#### `macro_break <file> <line>`

Set a breakpoint on a specific line of a macro definition. `<file>` is the source file containing the `#define` and `<line>` is the line number of macro within that file. macro_break sets breakpoints at all call sites where that line is instantiated.
 
```
(gdb) macro_break src/macros.h 42
```
 
#### `macro_line_asm`
 
Display the assembly instructions corresponding to the current macro body line.
 
```
(gdb) macro_line_asm
```
 
#### `print <name>` (macro-aware)
 
Enables printing the runtime value of a macro parameter or local variable by name.
 
```
(gdb) print x  
```

### How to run tests 

1. Add dependencies

```bash
git submodule update --init --recursive
```

2.Activate the virtual environment:

```bash
source /opt/venv/bin/activate
```

3. Run tests
```bash
/path/to/debugger-improvement/tests/test.sh
```

## VS Code Extension (Optional)

The repository includes the macro-highlight.vsix Visual Studio Code extension that provides visual support for macro 
debugging.

### Install the Extension

Install extension with:

```bash
code --install-extension macro-highlight.vsix
```

### Configure VS Code for Macro Debugging

Create a `.vscode/launch.json` file in your workspace. Configure the launch configuration for the executable you want 
to debug.

Example:

```json
{
    "version": "0.2.0",
    "configurations": [
        {
            "name": "Debug C++ with Plugin",
            "type": "cppdbg",
            "request": "launch",
            "program": "/path/to/executable",
            "cwd": "/path/to/project",
            "MIMode": "gdb",
            "miDebuggerPath": "/path/to//usr/bin/gdb",
            "stopAtEntry": true,
            "setupCommands": [
                {
                    "text": "-enable-pretty-printing",
                    "ignoreFailures": true
                },
                {
                    "text": "source /path/to/debugger-improvement/gdb_plugin/gdb.py",
                    "ignoreFailures": false
                }
            ]
        }
    ]
}
```

Replace the placeholder paths with paths appropriate for your project.

#### Features
 
- **Macro Step** (`F8`) – step into the first line of macro expansion, similar to *Step Into*.
- **Macro Next** (`F9`) – step over the next line within a macro, similar to *Step Over*.
- **Set Macro Breakpoint** (`Ctrl+Alt+B` / `Cmd+Alt+B`) – put your cursor on the line you want to break at, then press the keybinding `Ctrl+Alt+B` and this toggles a macro-aware breakpoint at the current line. Breakpoints are shown with a custom gutter icon.Alternatively, right-click the line and choose **Set Macro Breakpoint** from the context menu.
- **Macro Line ASM** (`F10`) – print the disassembly for the current macro line to the Debug Console.

- **Current-line highlighting** – the line you're stopped on inside a macro is highlighted in the editor with an inline `◀️ macro` marker.
- **Status bar controls** – buttons for Macro Step, Macro Next, and Macro ASM appear in the status bar while a session is active.
- **Debug toolbar integration** – the same three actions are also available in the debug toolbar during a  session.


## Environment

> **Note:** All experiments were conducted on an **Ubuntu 22.04** environment.  
> For reproducibility, the provided Dockerfile recreates the same installation setup, including dependencies, LLVM/Clang tools, and GDB 16.2.
