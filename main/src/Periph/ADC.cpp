#include "ADC.h"

static const char* TAG = "ADC";

ADC::ADC(adc_unit_t unit) : unit(unit){
#ifdef CODEE_SIM
	// QEMU has no ADC peripheral. Battery is stubbed in sim builds.
	return;
#endif
	const adc_oneshot_unit_init_cfg_t config = {
			.unit_id = unit,
			.clk_src = ADC_RTC_CLK_SRC_DEFAULT,
			.ulp_mode = ADC_ULP_MODE_DISABLE
	};
	ESP_ERROR_CHECK(adc_oneshot_new_unit(&config, &hndl));
}

ADC::~ADC(){
#ifdef CODEE_SIM
	return;
#endif
	ESP_ERROR_CHECK(adc_oneshot_del_unit(hndl));
}

void ADC::config(adc_channel_t chan, const adc_oneshot_chan_cfg_t& cfg){
#ifdef CODEE_SIM
	return;
#endif
	ESP_ERROR_CHECK(adc_oneshot_config_channel(hndl, chan, &cfg));
}

adc_unit_t ADC::getUnit() const{
	return unit;
}

esp_err_t ADC::read(adc_channel_t chan, int& valueOut, const adc_cali_handle_t cali) const{
#ifdef CODEE_SIM
	// Mid-scale raw reading (~2048) keeps any calibration maths happy.
	valueOut = 2048;
	return ESP_OK;
#endif
	if(cali != nullptr){
		return adc_oneshot_get_calibrated_result(hndl, cali, chan, &valueOut);
	}else{
		return adc_oneshot_read(hndl, chan, &valueOut);
	}
}
