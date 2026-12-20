# BA LANGUAGE support for Visual Studio Code

This repository includes a lightweight VS Code extension for `.bal` files and workspace tasks for compiling/running BAL programs.

## Android (Termux + code-server)

The official code-server Termux package is available through TUR:

```sh
pkg install tur-repo
pkg install code-server
```

From Termux, start the editor with the BAL repository open:

```sh
code-server --bind-addr 127.0.0.1:8080 ~/BA-LANGUAGE
```

Open `http://127.0.0.1:8080` in the same phone's browser. The first run creates `~/.config/code-server/config.yaml`; use the password stored there to sign in. Keep Termux and the code-server process running while using the editor. Stop it with `Ctrl+C` in the terminal where it is running.

Install the BAL extension from the packaged VSIX if it is not already installed:

```sh
code-server --install-extension ~/BA-LANGUAGE/editors/vscode/ba-language/ba-language-support-0.3.0.vsix
```

Open a `.bal` file and use **Terminal → Run Build Task** / `Ctrl+Shift+B` to build and run it. Clang must be installed (`pkg install clang`).

## Windows, Linux or macOS (desktop VS Code)

1. Install [Visual Studio Code](https://code.visualstudio.com/) and Clang (or another compatible C compiler named `clang`).
2. Clone this repository and open the `BA-LANGUAGE` folder in VS Code.
3. Install the BAL extension: open Extensions, choose **… → Install from VSIX...**, and select `editors/vscode/ba-language/ba-language-support-0.3.0.vsix`.
4. Open any `.bal` file and press `Ctrl+Shift+B` (`Cmd+Shift+B` on macOS). Select **BAL: Build and Run Current File**.

The workspace tasks compile `compiler/main.c` and run the active `.bal` file. On Windows the task writes `bal.exe`; on Linux, macOS and Termux it writes `bal`. The runtime's relative file paths use the repository root as the working directory.

## Extension development

Open `editors/vscode/ba-language` as a folder in VS Code and press `F5` to launch an Extension Development Host. Open a `.bal` file in that window to test the extension.

## Package a new VSIX

From `editors/vscode/ba-language` run:

```sh
npx @vscode/vsce package
```

Extension version 0.3.0 adds autocomplete for declarations in the current file and compiler-backed lexer/parser diagnostics. Build the BAL compiler in the workspace first; the server invokes `bal --check` without executing the source. If the compiler binary is unavailable, lightweight delimiter/string checks are used. Runtime diagnostics, semantic type checking, go-to-definition, debugging and refactoring are not implemented yet.
