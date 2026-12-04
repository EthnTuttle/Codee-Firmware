#include "Input.h"
#include "Util/Events.h"
#include <Util/stdafx.h>
#include <driver/gpio.h>

const std::unordered_map<Input::Button, const char*> Input::PinLabels{
		{ A,     "A" },
		{ B,     "B" },
		{ C,     "C" },
		{ D,     "D" },
};

Input::Input(bool invertLogic) : SleepyThreaded(SleepTime, "Input",
#ifdef CODEE_SIM
		// The sim's scan() logs synthetic presses; printf needs more headroom
		// than the 2 KB the hardware build allocates.
		4096,
#else
		2048,
#endif
		6, 0), invertLogic(invertLogic){
	setupPins();
}

Input::~Input(){
	stop();
}

void Input::begin(){
	setupPins();
	start();
}

void Input::end(){
	stop();
}

void Input::setupPins(){
	auto mask = 0ULL;
	for(const auto& pair: PinMap){
		const auto port = pair.first;
		const auto pin = pair.second;

		btnState[port] = false;
		dbTime[port] = 0;

		mask |= (1ULL << pin);
	}

	gpio_config_t io_conf = {
			.pin_bit_mask = mask,
			.mode = GPIO_MODE_INPUT,
			.pull_up_en = invertLogic ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
			.pull_down_en = invertLogic ? GPIO_PULLDOWN_DISABLE : GPIO_PULLDOWN_ENABLE,
			.intr_type = GPIO_INTR_DISABLE
	};
	gpio_config(&io_conf);
}

std::unordered_map<Input::Button, bool> Input::getState(){
	return btnState;
}

void Input::sleepyLoop(){
	scan();
}

void Input::scan(){
#ifdef CODEE_SIM
	// Deterministic synthetic input: cycle A -> B -> C -> D, each held for
	// 300 ms every 2.5 s. This walks the UI through menus, screens and games.
	static constexpr uint64_t CycleMs = 2500;
	static constexpr uint64_t PressMs = 300;
	static constexpr const char* Names[] = { "A", "B", "C", "D" };
	static uint64_t lastCycle = (uint64_t) -1;
	static uint64_t lastBeat = 0;

	const uint64_t now = millis();
	const uint64_t cycle = now / CycleMs;
	const int idx = (int) (cycle % 4);
	const uint64_t pos = now % CycleMs;

	for(int i = 0; i < 4; i++){
		if(i == idx && pos < PressMs){
			pressed((Button) i);
		}else{
			released((Button) i);
		}
	}

	if(cycle != lastCycle){
		lastCycle = cycle;
		printf("[SIM] input cycle %llu: press %s\n", (unsigned long long) cycle, Names[idx]);
	}
	if(now - lastBeat >= 5000){
		lastBeat = now;
		printf("[SIM] alive t=%llu ms\n", (unsigned long long) now);
	}
	return;
#endif

	for(const auto& pair: PinMap){
		const auto port = pair.first;
		const auto pin = pair.second;

		bool state = invertLogic ^ gpio_get_level(pin);

		if(state){
			pressed(port);
		}else{
			released(port);
		}
	}
}

void Input::pressed(Input::Button btn){
	if(btnState[btn]){
		dbTime[btn] = 0;
		return;
	}

	auto t = millis();

	if(dbTime[btn] == 0){
		dbTime[btn] = t;
		return;
	}else if(t - dbTime[btn] < DebounceTime){
		return;
	}

	btnState[btn] = true;
	dbTime[btn] = 0;

	Data data = {
			.btn = btn,
			.action = Data::Press
	};
	Events::post(Facility::Input, data);
}

void Input::released(Input::Button btn){
	if(!btnState[btn]){
		dbTime[btn] = 0;
		return;
	}

	auto t = millis();

	if(dbTime[btn] == 0){
		dbTime[btn] = t;
		return;
	}else if(t - dbTime[btn] < DebounceTime){
		return;
	}

	btnState[btn] = false;
	dbTime[btn] = 0;

	Data data = {
			.btn = btn,
			.action = Data::Release
	};
	Events::post(Facility::Input, data);
}
