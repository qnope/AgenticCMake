#include <cstdio>
int core_value();
int main() { std::printf("value %d\n", core_value()); return core_value() == 42 ? 0 : 1; }
