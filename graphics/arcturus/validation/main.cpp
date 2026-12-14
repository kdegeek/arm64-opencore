#include <cstring>

#include <cstdlib>

#include "arcturus-engine/command.hpp"
#include "test.hpp"

int main(int argc, char** argv) {
    int ran = 0;
    // ARCTURUS_ENGINE_POISON=1: unzeroed memory is filled with garbage (command.hpp: setPoisonUnzeroed), so that a
    // test passes only if nothing reads what its writer left out (make test-poison)
    const char* poison = std::getenv("ARCTURUS_ENGINE_POISON");
    arcturus::engine::setPoisonUnzeroed(poison != nullptr && std::strcmp(poison, "1") == 0);
    for (const test::Case& c : test::cases()) {
        if (argc > 1 && strstr(c.name, argv[1]) == nullptr) {
            continue;
        }
        int before = test::failures();
        c.run();
        std::printf("%s %s\n", test::failures() == before ? "ok  " : "FAIL", c.name);
        ran++;
    }
    std::printf("%d tests, %d failed checks\n", ran, test::failures());
    return test::failures() == 0 ? 0 : 1;
}
