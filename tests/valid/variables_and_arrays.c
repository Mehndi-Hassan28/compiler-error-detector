const int MAX_SIZE = 10;
double global_pi = 3.14159;

int main() {
    int a = 5, b = 10, c;
    float f = 2.5f;
    float g = .75;
    double sci = 1.25e-3;
    int hex = 0x1A2F;
    char ch = 'A';
    char nl = '\n';
    char msg[32] = "Compiler PBL";
    int arr[5] = {1, 2, 3, 4, 5};
    int implicit_arr[] = {10, 20, 30,};
    int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
    c = sizeof(int) + sizeof(arr) + arr[0] + matrix[1][2] + hex;
    if (a < b && f > g && sci >= 0.0) {
        ch = 'Z';
        nl = '\t';
    }
    return c;
}
