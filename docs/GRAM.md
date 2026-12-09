# Gram

[Gram](https://gram-editor.com) is a free, open-source code editor. It is
confirmed to work as an IDE for the C++ portions of CoMaps.

## Setup

First, follow the [installation steps](INSTALL.md) to verify that CoMaps builds
okay from the command line.

## Debug Tasks Configuration

Make sure that `CodeLLDB` is allowed to download the binary in Gram's `settings.jsonc`:

```jsonc
{
  // ...
  "dap": {
    "CodeLLDB": {
      "allow_binary_download": true,
    },
  },
}
```

In the workspace debug tasks configuration (_debugger: open project debug tasks_
in the command palette) set up debug configuration for the executable you would
like to debug. For example, for the desktop app:

```jsonc
[
  // ...
  {
    "label": "debug desktop",
    "build": {
      "command": "tools/unix/build_omim.sh",
      "args": ["-d", "desktop"],
    },
    "adapter": "CodeLLDB",
    "request": "launch",
    "program": "$GRAM_WORKTREE_ROOT/../omim-build-debug/CoMaps",
    "cwd": "$GRAM_WORKTREE_ROOT/../omim-build-debug",
  },
]
```

## Language Server

Make sure `compile_commands.json` can be found by clangd: have CMake create the
file in `comaps/build` directory.

```sh
mkdir build
cd build
cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=1 ..
```

Check that `clangd` is enabled in `settings.jsonc`:

```jsonc
{
  // ...
  "language_servers": [
    // ...
    "clangd",
  ],
}
```

This should be enough to have code navigation and error highlighting enabled.
