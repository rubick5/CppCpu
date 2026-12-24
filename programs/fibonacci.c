// Works out the 20th Fibonacci number and exits with its low 8 bits:
// 6765 & 0xFF = 109.
//
//   cmake --build --preset dev --target run_fibonacci

int main(void) {
    unsigned n = 20;
    // Hides n's value from the compiler, which would otherwise work out the
    // whole answer itself and leave no loop to run.
    __asm__ volatile("" : "+r"(n));

    unsigned a = 0;
    unsigned b = 1;
    while (n-- > 0) {
        unsigned next = a + b;
        a = b;
        b = next;
    }
    return a & 0xFF;
}
