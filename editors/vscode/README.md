# BA LANGUAGE support for Visual Studio Code

This folder contains the first VS Code language extension for BA LANGUAGE (BAL): `.bal` file recognition, syntax highlighting, bracket/comment configuration, and snippets.

## Install the extension

1. Open this repository in VS Code.
2. Open **Extensions** and choose **Install from VSIX** after packaging, or use the extension-development method below.

### Run as an extension development project

1. Open `editors/vscode/ba-language` as a folder in VS Code.
2. Press `F5` to launch an Extension Development Host.
3. Open a `.bal` file in that new window. The language mode should show **BA LANGUAGE**.

### Package for installation

Install Node.js and `@vscode/vsce`, then run from `editors/vscode/ba-language`:

```sh
npx @vscode/vsce package
code --install-extension ba-language-support-0.1.0.vsix
```

## Run BAL programs

Open the repository root as the VS Code workspace. Install Clang and make sure `clang` is on PATH. Open any `.bal` file and press `Ctrl+Shift+B` (or `Cmd+Shift+B` on macOS), then choose **BAL: Build and Run Current File** if prompted. The workspace task compiles `compiler/main.c` and runs the active `.bal` file.

The runtime's relative file paths use the repository root as the working directory.
