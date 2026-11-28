#include <stdio.h>

void test_ir_round_trip();
void test_ir_rejects_bit_flips();
void test_ir_rejects_session_zero();
void test_ir_matches_irbasic_layout();
void test_next_session_wraps();
void test_parse_checks_size_version_type();

int main() {
    test_ir_round_trip();
    test_ir_rejects_bit_flips();
    test_ir_rejects_session_zero();
    test_ir_matches_irbasic_layout();
    test_next_session_wraps();
    test_parse_checks_size_version_type();
    printf("deluminator core: ok\n");
    return 0;
}
