#include <cassert>
#include <cstdint>
#include <limits>

#include "sticky_sleep_schedule.h"

int main()
{
    StickyScheduler scheduler;
    // Even an already-populated old-version queue is rebuilt from scratch.
    assert(scheduler.schedule(2U, 1001U, StickyScheduledEventType::System));
    assert(scheduler.schedule(3U, 1002U, StickyScheduledEventType::System));
    sticky_sleep_schedule_configure(scheduler, 1000U, 0U);
    StickyScheduledEvent event;
    assert(scheduler.count() == 1U);
    assert(scheduler.next(1000U, event));
    assert(event.type == StickyScheduledEventType::DailyRefresh);
    assert(event.epoch_seconds == 86460U);
    assert(sticky_sleep_schedule_wake_us(scheduler, 1000U) == 85445000000ULL);

    sticky_sleep_schedule_configure(scheduler, 86460U, 0U);
    assert(scheduler.next(86460U, event));
    assert(event.epoch_seconds == 172860U);
    sticky_sleep_schedule_configure(scheduler, 10801U, 10805U);
    assert(scheduler.count() == 2U);
    assert(scheduler.next(10801U, event));
    assert(event.type == StickyScheduledEventType::System);
    assert(sticky_sleep_schedule_wake_us(scheduler, 10801U) == 1000000ULL);
    sticky_sleep_schedule_configure(scheduler, 10801U, 10801U);
    assert(scheduler.count() == 1U);

    const uint32_t last = std::numeric_limits<uint32_t>::max();
    sticky_sleep_schedule_configure(scheduler, last, 0U);
    assert(scheduler.count() == 0U);
    assert(sticky_sleep_schedule_wake_us(scheduler, last) == 0U);
    sticky_sleep_schedule_configure(scheduler, last - 1U, last);
    assert(sticky_sleep_schedule_wake_us(scheduler, last - 1U) == 1000000ULL);

    assert(sticky_sleep_schedule_is_daily_window(0U, 0U));
    assert(sticky_sleep_schedule_is_daily_window(0U, 1U));
    assert(!sticky_sleep_schedule_is_daily_window(3U, 0U));
    assert(!sticky_sleep_schedule_is_daily_window(23U, 59U));
    sticky_sleep_schedule_configure(scheduler, 86400U, 86460U);
    assert(scheduler.count() == 1U); // identical daily requests are coalesced
    assert(sticky_sleep_schedule_wake_us(scheduler, 86400U) == 45000000ULL);
    // Rolled-back idle sleeps back off instead of retrying every poll.
    assert(sticky_sleep_retry_delay_ms(0U) == 60000U);
    assert(sticky_sleep_retry_delay_ms(1U) == 60000U);
    assert(sticky_sleep_retry_delay_ms(2U) == 120000U);
    assert(sticky_sleep_retry_delay_ms(5U) == 960000U);
    assert(sticky_sleep_retry_delay_ms(6U) == 1800000U);
    assert(sticky_sleep_retry_delay_ms(255U) == 1800000U);

    return 0;
}
