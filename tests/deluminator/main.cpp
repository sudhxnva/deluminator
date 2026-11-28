#include <stdio.h>

void test_ir_round_trip();
void test_ir_rejects_bit_flips();
void test_ir_rejects_session_zero();
void test_ir_matches_irbasic_layout();
void test_next_session_wraps();
void test_parse_checks_size_version_type();
void test_mix_red_blue_is_purple();
void test_mix_red_green_is_yellow();
void test_mix_with_off_and_both_off();
void test_lerp_endpoints_and_mid();
void test_stack_capture_settle_lifo();
void test_stack_fifth_capture_stays_on_tip();
void test_stack_capture_rejected_when_full();
void test_stack_capture_rejected_when_tip_lit();
void test_stack_record_round_trip();
void test_decide_table();
void test_debounce_ignores_bounce();

int main() {
    test_ir_round_trip();
    test_ir_rejects_bit_flips();
    test_ir_rejects_session_zero();
    test_ir_matches_irbasic_layout();
    test_next_session_wraps();
    test_parse_checks_size_version_type();
    test_mix_red_blue_is_purple();
    test_mix_red_green_is_yellow();
    test_mix_with_off_and_both_off();
    test_lerp_endpoints_and_mid();
    test_stack_capture_settle_lifo();
    test_stack_fifth_capture_stays_on_tip();
    test_stack_capture_rejected_when_full();
    test_stack_capture_rejected_when_tip_lit();
    test_stack_record_round_trip();
    test_decide_table();
    test_debounce_ignores_bounce();
    printf("deluminator core: ok\n");
    return 0;
}
