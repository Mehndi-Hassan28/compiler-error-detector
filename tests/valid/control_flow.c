int main() {
    int x = 10;
    int sum = 0;

    if (x > 0)
        if (x > 5)
            sum = 1;
        else
            sum = 2;

    if (x == 10) {
        sum += 10;
    } else if (x == 20) {
        sum += 20;
    } else {
        sum += 30;
    }

    int i = 0;
    while (i < 5) {
        i++;
        if (i == 2) {
            continue;
        }
        sum += i;
    }

    do {
        x--;
    } while (x > 0);

    for (int j = 0; j < 10; j++) {
        if (j == 7) {
            break;
        }
        sum += j;
    }

    for (;;) {
        break;
    }

    switch (sum) {
        case 0:
            sum = -1;
            break;
        case 1:
        case 2:
            sum = 2;
            break;
        default:
            sum = 0;
            break;
    }

    return sum;
}
