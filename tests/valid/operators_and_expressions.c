int main() {
    int a = 10, b = 3, c = 0;
    c = a + b - 2 * 4 / 2 % 3;
    c += 5;
    c -= 1;
    c *= 2;
    c /= 2;
    c %= 7;

    int cond = (a > b && b >= 3) || (a != b && !(a == 0));
    int max_val = (a > b) ? a : b;
    int unary = -a + (+b) + (++c) - (--max_val) + c++ - b--;

    if (cond && unary <= 100) {
        return max_val;
    }
    return 0;
}
