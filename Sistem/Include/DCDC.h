/*
 * DCDC.h
 *
 *  Created on: May 8, 2026
 *      Author: uporabnik
 */

#ifndef INCLUDE_DCDC_H_
#define INCLUDE_DCDC_H_

#include "bq25756e.h"


//zamišljen loop:
/*
 * vklopimo celico, dcdc začne z 500mA input current limit-a in slope-up do 1A (idle) / 6A (race)
 *
 * 2 opciji:
 * -uporabimo mppt funkcijo na začetku dirke, da določimo napetost mpp in tisto vrednost uporabimo kot spodnjo mejo
 * -določimo napetost mpp z meritvijo (v lab-u) in jo določimo kot spodnjo mejo že vnaprej
 *
 * preverjamo za napake vsako sekundo (input U,I normalna, capacitor voltage reporting, driver_status(če je kaj narobe z samim DCDC driver IC-jem))
 */
/////////PRIMER UPORABE
#if 0
//nastavimo in vklopimo polnjenje
DCDC_init();
DCDC_OnOff(1);

while(1){
	//nekakšen service routine, ki vsako sekundo preveri stanje converterja
	if(/*1s minila*/){
		//preverimo če je zaznana kakšna napaka
		if(DCDC_routine() != 0){
			//v primeru napake izklopimo polnjenje
			DCDC_OnOff(0);
		}
	}

	//Z funkcijama DCDC_idle in DCDC_race spreminjamo omejitev vhodnega toka, in s tem spremenimo breme na celici

}


#endif

typedef enum{
	VseOK,
	InputUV,	//UV->UnderVoltage
	InputOV,	//OV->OverVoltage
	InputOC,	//OverCurrent
	CapUV,	//Output side Undervoltage
	CapOV,	//Output side Overvoltage
	NapakaIC
} napake_enum_t;

//funkcije

//initialize funkcija, ki nastavi registre na dcdc čipu
void DCDC_init(I2C_HandleTypeDef *i2c_h);

//rutinsko preverjeranje napak, vrne kodo napake -> definirane v enum
//če vrne 0 potem je vse uredu
uint8_t DCDC_routine(	uint16_t *vac_mV, uint16_t *iac_mA,
						uint16_t *vbat_mV, uint16_t *ibat_mA,
						uint16_t *iset_mA,
						uint16_t low_iset, uint16_t max_iset);

//nastavitev v idle mode, vhodni tok omejen na 1A
void DCDC_idle(void);

//nastavitev v race mode, vhodni tok omejen na max, opravi se mppt sweep pri obremenitvi
void DCDC_race(void);

//funkcija za merjenje h2 celice, za kasnejšo nastavitev -> logika: spodnjo nap. mejo nastavimo na konec linearnega dela ui-karakteristike h2 celice
uint16_t DCDC_MPPT_test(void);	//vrne napetsost pri kateri mpp v mV

//funkcija za počasno spreminjanje vhodnega toka
uint16_t DCDC_currentRamp(uint16_t koncna_napetost, uint16_t slope, uint32_t ramp_interval);

//funkcija za vklop(1) in izklop(0) polnjenja
void DCDC_OnOff(uint8_t OnOff);

//prebere vhodno napetost
void DCDC_print_config(void);

//nastavi ADC za merjenje
void DCDC_ADC_setup(void);

//ponastavi vse registre
void DCDC_reg_reset(void);

//Nastavimo spodnjo mejo vhodne napetosti v mV
void DCDC_InputVoltageLimit(uint16_t input_voltage);


void DCDC_precharge_enable(void);

//krmiljenje purge ventila namesto stat pina
void DCDC_Purge(void);

/* Read the four BQ25756E ADC measurements in one call */
void DCDC_get_measurements(uint16_t *vac_mV, uint16_t *iac_mA,
                            uint16_t *vbat_mV, uint16_t *ibat_mA);


#endif /* INCLUDE_DCDC_H_ */
