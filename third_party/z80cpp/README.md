## z80cpp
#### Z80 core in C++

That's a port from Java to C++ of my [Z80Core](https://github.com/jsanchezv/Z80Core).

To build:
```
mkdir build
cd build
cmake ..
make
```
Then, you have an use case at dir *example*.

The core have the same features of [Z80Core](https://github.com/jsanchezv/Z80Core):

* Complete instruction set emulation
* Emulates the undocumented bits 3 & 5 from flags register
* Emulates the MEMPTR register (known as WZ in official Zilog documentation)
* Strict execution order for every instruction
* Precise timing for all instructions, totally decoupled from the core

#### Usage

Derive your machine from `Z80operations` and give it a `Z80`:

```cpp
class Machine : public Z80operations {
    Z80 cpu;    // cpu(this)
    ...
};
```

If speed matters, use `Z80Core` with your own class and make it `final`. The core
then calls the machine directly, without virtual calls, and the compiler can
inline the memory accesses:

```cpp
class Machine final : public Z80operations {
    friend class Z80Core<Machine>;    // only if the methods are private
    Z80Core<Machine> cpu;             // cpu(this)
    ...
};
```

Each class used with `Z80Core` gets its own copy of the core, so the program grows.

`Z80Regs` is the base of both: registers, flags, interrupt state and breakpoints,
for code that has to work with the Z80 of any machine (debuggers, snapshots...).

*jspeccy at gmail dot com*
