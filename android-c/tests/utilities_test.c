#include "../app/src/main/cpp/utilities.h"
#include "../app/src/main/cpp/qr.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check(int category, int family, int variant, const char *input, const char *expected) {
    char output[2048];
    if (!ct_execute(category, family, variant, input, output, sizeof(output))) {
        fprintf(stderr, "Operation failed (%d, %d, %d): %s\n", category, family, variant, output);
        assert(0);
    }
    if (strstr(output, expected) == NULL) {
        fprintf(stderr, "Unexpected output (%d, %d, %d): %s\n", category, family, variant, output);
        assert(0);
    }
}

int main(void) {
    unsigned char qr[CT_QR_SIZE][CT_QR_SIZE];
    assert(ct_qr_encode("A", qr));
    assert(qr[0][0] == 1 && qr[1][1] == 0 && qr[2][2] == 1);
    assert(ct_qr_encode("12345678901234567", qr));
    assert(!ct_qr_encode("", qr));
    assert(!ct_qr_encode("123456789012345678", qr));
    assert(!ct_qr_encode("cafe\xc3\xa9", qr));

    int total = 0;
    assert(ct_category_count() == 10);
    for (int category = 0; category < ct_category_count(); ++category) {
        int families = ct_family_count(category);
        for (int family = 0; family < families; ++family) {
            int variants = ct_tool_count(category, family);
            assert(variants > 0);
            for (int variant = 0; variant < variants; ++variant) {
                assert(ct_tool_at(category, family, variant) != NULL);
                total++;
            }
        }
    }
    assert(total == 100);

    check(0, 0, 0, "CronoTools", "CRONOTOOLS");
    check(1, 0, 0, "Crono Tools", "Caratteri: 11");
    check(2, 0, 0, "Ciao mondo", "Q2lhbyBtb25kbw==");
    check(2, 1, 0, "ciao mondo & Crono", "ciao%20mondo%20%26%20Crono");
    check(2, 1, 1, "ciao%20mondo", "ciao mondo");
    check(2, 3, 0, "{\"ok\":true}", "\"ok\": true");
    check(3, 0, 0, "{\"ok\":true}", "JSON valido");
    check(3, 0, 1, "$.nome\n{\"nome\":\"Ada\"}", "Ada");
    check(3, 0, 2, "[1,1,2]", "[1,2]");
    check(3, 1, 1, "nome,eta\nAda,36", "{\"nome\":\"Ada\",\"eta\":\"36\"}");
    check(4, 0, 0, "2 + (3 * 4) ^ 2", "146");
    check(4, 0, 8, "24\n36", "MCD: 12");
    check(5, 0, 3, "2024-01-31\n1", "2024-02-01");
    check(5, 0, 4, "2024-01-31\n1", "2024-02-29");
    check(6, 0, 7, "#000000\n#ffffff", "21.00:1");
    check(7, 0, 2, "A", "01000001");
    check(7, 1, 0, "Hello", "Uryyb");
    check(9, 0, 0, "a,b\n1,2", "a\tb");
    check(9, 1, 6, "[1,2,3]", "Tipo: array");

    puts("Native utilities: 100 catalog entries, focused operations, and QR bounds passed.");
    return 0;
}
