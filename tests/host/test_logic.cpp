// Host-side unit tests for pure firmware logic (no ESP-IDF, no hardware).
// Build and run with tests/host/run.sh
#include <cstdio>
#include <cstdint>
#include <string>

#include "Services/Stats.hpp"
#include "Util/Hysteresis.h"

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                              \
	do {                                                                         \
		++checks;                                                                \
		if(!(cond)) {                                                            \
			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
			++failures;                                                          \
		}                                                                        \
	} while(0)

#define CHECK_EQ(a, b)                                                           \
	do {                                                                         \
		++checks;                                                                \
		auto _a = (a);                                                           \
		auto _b = (b);                                                           \
		if(!(_a == _b)) {                                                        \
			std::printf("FAIL %s:%d: %s == %s (%lld vs %lld)\n", __FILE__,       \
			            __LINE__, #a, #b, (long long) _a, (long long) _b);       \
			++failures;                                                          \
		}                                                                        \
	} while(0)

static void test_stats_add_clamps() {
	Stats full{ 100, 100, 65535 };
	Stats add{ 10, 10, 10 };
	Stats result = full + add;
	CHECK_EQ(result.happiness, 100);
	CHECK_EQ(result.oilLevel, 100);
	CHECK_EQ(result.experience, 65535);
}

static void test_stats_sub_clamps() {
	Stats empty{ 0, 0, 0 };
	Stats sub{ 5, 3, 1 };
	Stats result = empty - sub;
	CHECK_EQ(result.happiness, 0);
	CHECK_EQ(result.oilLevel, 0);
	CHECK_EQ(result.experience, 0);
}

static void test_stats_normal() {
	Stats a{ 50, 40, 100 };
	Stats b{ 10, 20, 25 };
	auto sum = a + b;
	CHECK_EQ(sum.happiness, 60);
	CHECK_EQ(sum.oilLevel, 60);
	CHECK_EQ(sum.experience, 125);

	auto diff = sum - b;
	CHECK(diff == a);
	CHECK(!(diff != a));
}

static void test_hourly_decay_does_not_underflow() {
	// StatsManager applies {5, 3, 0} per hour; repeated application must stop at 0.
	Stats stats{ 2, 1, 0 };
	const Stats hourly{ 5, 3, 0 };
	for(int i = 0; i < 10; ++i) {
		stats = stats - hourly;
	}
	CHECK_EQ(stats.happiness, 0);
	CHECK_EQ(stats.oilLevel, 0);
	CHECK_EQ(stats.experience, 0);
}

static void test_hysteresis_sticky() {
	Hysteresis h({ 0, 4, 15, 30, 50, 70, 90, 100 }, 3);
	CHECK_EQ(h.update(2), 0);
	// 5 is still inside level 0's upper margin (4 + 3).
	CHECK_EQ(h.update(5), 0);
	CHECK_EQ(h.update(8), 1);
	// Within the margin, the level must not flap back down.
	CHECK_EQ(h.update(4), 1);
	CHECK_EQ(h.update(1), 1);
	// Well below the level boundary crosses back.
	CHECK_EQ(h.update(0), 0);
}

static void test_hysteresis_bounds() {
	Hysteresis h({ 0, 4, 15, 30, 50, 70, 90, 100 }, 3);
	CHECK_EQ(h.reset(0), 0);
	CHECK_EQ(h.reset(3), 0);
	CHECK_EQ(h.reset(100), 6); // top level index: 7 thresholds -> 6 levels after 0
	// Still inside the top level's lower margin (90 - 3).
	CHECK_EQ(h.update(88), 6);
	CHECK_EQ(h.update(85), 5);
}

int main() {
	test_stats_add_clamps();
	test_stats_sub_clamps();
	test_stats_normal();
	test_hourly_decay_does_not_underflow();
	test_hysteresis_sticky();
	test_hysteresis_bounds();

	if(failures) {
		std::printf("%d/%d host checks FAILED\n", failures, checks);
		return 1;
	}
	std::printf("OK: %d host checks passed\n", checks);
	return 0;
}
