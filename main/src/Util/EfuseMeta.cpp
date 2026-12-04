#include "EfuseMeta.h"
#include "stdafx.h"

bool EfuseMeta::check(){
#ifdef CODEE_SIM
	CachedPID = PID;
	CachedRevision = HWRevision;
	printf("Cached PID: %d, rev: %d (simulated)\n", CachedPID, CachedRevision);
	return true;
#endif

	readPID(CachedPID);
	readRev(CachedRevision);

	printf("Cached PID: %d, rev: %d\n", CachedPID, CachedRevision);

	if(CachedPID == PID){
		return true;
	}

	log();

	return false;
}

bool EfuseMeta::write(){
	esp_err_t err = esp_efuse_batch_write_begin();
	if(err != ESP_OK){
		return false;
	}

	err = esp_efuse_write_field_blob((const esp_efuse_desc_t**) PID_Blob, &PID, 16);
	if(err != ESP_OK){
		return false;
	}

	err = esp_efuse_write_field_blob((const esp_efuse_desc_t**) Rev_Blob, &HWRevision, 8);
	if(err != ESP_OK){
		return false;
	}


	err = esp_efuse_batch_write_commit();
	if(err != ESP_OK){
		return false;
	}

	return true;
}

void EfuseMeta::log(){
	ESP_LOGE("Hardware check", "PID (0x%04x), rev(0x%02x) does not match software (0x%04x).", CachedPID, CachedRevision, PID);
}

bool EfuseMeta::readPID(uint16_t& pid){
#ifdef CODEE_SIM
	pid = PID;
	return true;
#endif

	const esp_err_t err = esp_efuse_read_field_blob((const esp_efuse_desc_t**) PID_Blob, &pid, 16);
	if(err != ESP_OK){
		return false;
	}

	return true;
}

bool EfuseMeta::readRev(uint8_t& Revision){
#ifdef CODEE_SIM
	Revision = HWRevision;
	return true;
#endif

	const esp_err_t err = esp_efuse_read_field_blob((const esp_efuse_desc_t**) Rev_Blob, &Revision, 8);
	if(err != ESP_OK){
		return false;
	}

	return true;
}

uint16_t EfuseMeta::getPID(){
	return CachedPID;
}

uint8_t EfuseMeta::getRev(){
	return CachedRevision;
}

uint16_t EfuseMeta::getHardcodedPID(){
	return PID;
}

uint16_t EfuseMeta::getHardcodedRev(){
	return HWRevision;
}
