# Drawing on Graphs to Visualize Sets


## Dependencies
We depend on CartoCrow/core, OGDF and HOLA.

* [core](https://github.com/cartocrow/core)
* [OGDF](https://github.com/ogdf/ogdf)
* [HOLA](https://github.com/shakfu/adaptagrams)

Build and install the CartoCrow [core](https://github.com/cartocrow/core) following the instructions in the README. The core will then be installed in the directory you indicate using `-DCMAKE_INSTALL_PREFIX=<install-directory>`.


## Compilation
You can build this module like any CMake project. Tell CMake where the core is installed using `-DCartoCrow_DIR=<install-directory>/lib/cmake/CartoCrow`.


## Usage
See the `data` folder for the data.


## License

Copyright (c) 2026 TU Eindhoven.
Licensed under the GPLv3.0 license. See LICENSE for details.
