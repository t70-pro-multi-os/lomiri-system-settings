# Lomiri System Settings

## i18n: Translating Lomiri System Settings into your Language

You can easily contribute to the localization of this project (i.e. the
translation into your language) by visiting (and signing up with) the
Hosted Weblate service:
https://hosted.weblate.org/projects/lomiri/lomiri-system-settings

The localization platform of this project is sponsored by Hosted Weblate
via their free hosting plan for Libre and Open Source Projects.

## Build, test and run
Currently Lomiri System Settings can't be run from a build directory but it can be installed to and run from a custom installation directory which allows to quickly test code changes with incremental CMake builds, without having to repeat a full rebuild and deploy cycle.
Note that the installation directory must be specified during configuration step, not after build step.

Example script to run in project's root directory:

```
#!/usr/bin/env bash

# exit on basic errors
set -eu

BUILD_DIR="$PWD/build/cli"
INSTALL_DIR="$PWD/install"

cmake -S . -B "$BUILD_DIR" -DCMAKE_INSTALL_PREFIX="$INSTALL_DIR" -DCMAKE_BUILD_TYPE=Debug
cmake --build "$BUILD_DIR" -j "$(nproc)"
ctest --test-dir "$BUILD_DIR"
cmake --install "$BUILD_DIR"
$INSTALL_DIR/bin/lomiri-system-settings
```

## Crossbuilder

You can also build with [crossbuilder](http://docs.ubports.com/en/latest/systemdev/testing-locally.html#cross-building-with-crossbuilder) (you may need to add manually dh-translations, e.g `crossbuilder inst-foreign dh-translations).

Run tests within the container `crossbuilder shell` and find the generated tests, currently on `lomiri-history-service/obj-..../tests/`.

## License

GPL v3.0 - see the [COPYING](COPYING) file for details

versions mentioned here are relevant to the current state of this README file. In the future, the branches and corresponding Ubuntu versions may change, so always verify the latest requirements before proceeding with your build.
