#include "test.h"
#include "core/sleep_save.h"

TEST(power_switch_and_suspend_mean_sleep) {
    EXPECT(power_event_is_sleep((unsigned)PWR_POWER_SWITCH));
    EXPECT(power_event_is_sleep((unsigned)PWR_SUSPENDING));
    EXPECT(power_event_is_sleep((unsigned)PWR_STANDBY));
    EXPECT(power_event_is_sleep((unsigned)PWR_POWER_SWITCH | 0x7Fu));   /* with battery percent bits */
}

TEST(resume_and_battery_reports_do_not_mean_sleep) {
    EXPECT(!power_event_is_sleep(0x00040000u));                          /* resume complete */
    EXPECT(!power_event_is_sleep((unsigned)PWR_RESUMING));
    EXPECT(!power_event_is_sleep((unsigned)PWR_RESUMING | (unsigned)PWR_SUSPENDING));
    EXPECT(!power_event_is_sleep(0x00000080u | 0x00000064u));            /* battery present, 100 % */
    EXPECT(!power_event_is_sleep(0));
}

TEST(save_request_is_pending_until_acknowledged) {
    SaveRequest r = { 0, 0 };
    EXPECT(!save_request_pending(&r));
    EXPECT(save_request_done(&r));
    save_request(&r);
    EXPECT(save_request_pending(&r));
    EXPECT(!save_request_done(&r));
    save_request_ack(&r);
    EXPECT(!save_request_pending(&r));
    EXPECT(save_request_done(&r));
}

TEST(two_requests_before_one_save_need_one_ack) {
    SaveRequest r = { 0, 0 };
    save_request(&r);
    save_request(&r);
    EXPECT(save_request_pending(&r));
    save_request_ack(&r);
    EXPECT(!save_request_pending(&r));
    EXPECT(save_request_done(&r));
}
