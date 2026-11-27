#include "test.hpp"

int main() {
    int failed_cases = 0;
    for (const auto& c : pxtest::registry()) {
        const int before = pxtest::failures();
        c.fn();
        const bool ok = pxtest::failures() == before;
        std::printf("%s %s\n", ok ? "ok    " : "FALHOU", c.name);
        if (!ok) ++failed_cases;
    }
    std::printf("\n%zu testes, %d falharam\n", pxtest::registry().size(), failed_cases);
    return failed_cases == 0 ? 0 : 1;
}
