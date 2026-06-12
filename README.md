# Template Module

Template repository for CartoCrow modules. This module contains only one simple function that uses CartoCrow as a demonstration. If you can compile and run this module on your machine, CartoCrow is installed correctly.


## Dependencies
This module depends on the following modules:

* [core](https://github.com/cartocrow/core)

Build and install the CartoCrow [core](https://github.com/cartocrow/core) following the instructions in the README. The core will then be installed in the directory you indicate using `-DCMAKE_INSTALL_PREFIX=<install-directory>`.


## Compilation

You can build this module like any CMake project. Tell CMake where the core is installed using `-DCartoCrow_DIR=<install-directory>/lib/cmake/CartoCrow`.


## Usage

(When you expand this template into an actual module, add a description on how to run the module on some example data here.)


## License

Copyright (c) <years> <copyright holder>
Licensed under the GPLv3.0 license. See LICENSE for details.
