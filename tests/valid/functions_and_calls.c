#include <stdio.h>

int add(int a, int b);
int factorial(int n);
void print_banner(void);

void print_banner(void) {
    printf("Hello, Compiler Error Detector!\n");
}

int add(int a, int b) {
    return a + b;
}

int factorial(int n) {
    if (n <= 1) {
        return 1;
    }
    return n * factorial(n - 1);
}

int main(void) {
    print_banner();
    int total = add(3, factorial(4));
    return total;
}
