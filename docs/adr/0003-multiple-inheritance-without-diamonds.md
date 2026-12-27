# Multiple inheritance without diamonds

Emerald organises data and behaviour in classes, and a class can inherit from several parents, as in C++. If two
parents share an ancestor that holds data, the class is a compile error. This keeps C++'s flexibility while avoiding
its duplicate or virtual base classes. It can be relaxed later without breaking existing code.

## Considered Options

- **Structs and interfaces, no inheritance:** simpler with ownership and less to build, but not the class model wanted.
- **One parent class plus interfaces:** avoids diamonds completely, but is less flexible.
- **One shared copy of the repeated ancestor:** allows diamonds, but makes reaching the shared data slower.
- **C++ rules, with a choice of one or two copies:** full control, but a well-known source of bugs.
