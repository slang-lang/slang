# The Slang Programming Language

The Slang programming language is syntactically similar to Java and functionally similar to C++ (hence slang). In contrast to Java it offers more advanced features like operator overloading and RAII (both known from C++) and relies heavily on const-correctness. Checked exceptions are present but are strongly mitigated in contrast to Java's checked exceptions, which makes it easier to work with. With the statically typed parser/interpreter design time errors will be catched at.. design time, in contrast to dynamically typed languages where many errors will simply occur at run time. So syntax errors will be detected before running your program.
Slang offers native data types like bool, double, float, int and string as well as user defined object types and a system library with data types similar to the Java boxed types like Integer and String. Collections like List, Map, etc. can be used with object and value types and can also be used as raw types (i.e. List == List< Object >).

## Building from source

These steps are tested on Ubuntu 24.04. You need a C++14 compiler, CMake 3.10 or newer and the development packages of libcurl, FastCGI and JsonCpp:

```sh
sudo apt-get update
sudo apt-get install -y git g++ make cmake libcurl4-openssl-dev libfcgi-dev libjsoncpp-dev
```

Clone and build:

```sh
git clone https://github.com/slang-lang/slang.git
cd slang
cmake -S . -B build -DBUILD=Release
cmake --build build --parallel "$(nproc)"
```

Use `-DBUILD=Debug` for a debug build, which is also the default. The binaries end up in `build/bin`, for example `build/bin/slang/slang`.

### Running the tests

The tests are looked up relative to the working directory, and imports are resolved through `SLANG_LIBRARY`:

```sh
cd Projects/TestSuite
SLANG_LIBRARY="$(pwd)/../Library" ../../build/bin/TestSuite/TestSuite
```

### Using libraries from another location

Installed libraries are found automatically. To use others, copy `CMake/Dependencies.cmake.tmp` to `CMake/Dependencies.cmake` and set the include paths there. The file is ignored by git, and paths set in it take precedence over detected ones. Libraries are linked by name, so for a library outside the default search path also set the environment variable `LIBRARY_PATH` when building.
