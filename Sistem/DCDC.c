/*
 * DCDC.c
 *
 *  Created on: May 8, 2026
 *      Author: enej
 */

#include "DCDC.h"
#include "timing_utils.h"
#include "stm32g4xx_hal_i2c.h"


BQ25756E_Handle DCDC_handle_t;

stopwatch_handle_t stopwatch_purge;
#define MIN_PURGE_PERIOD 10000
#define PURGE_LENGTH 200

stopwatch_handle_t stopwatch_ramp;
//#define RAMP_INTERVAL 100


void DCDC_init(I2C_HandleTypeDef *i2c_h){

	static uint16_t outset = 0;
	outset = bq25756e_get_charge_voltage_limit(&DCDC_handle_t);
	if(outset != 1566){
	//nastavitev adc na one-shot conversion:
	//bq25756e_configure_adc(&DCDC_handle_t, true, true, 0x00, true, false);

	//merjenje casa za purge
	TIMUT_stopwatch_set_time_mark(&stopwatch_purge);
	//vhodni tok omejen na: 1A -> izračunano na največ 3.75A, treba pomerit
	//ideja ramp-upa vhodnega toka ob zagonu, da ne preobremenimo celice preveč sunkovito -> glej kodo od aljaža
	//izhodni tok omejenna: 5A -> najbolj pomembna nastavitev je omejitev vhodnega toka, mogoče lahko še dvignemo to omejitev
	//vhodna napetost spodnja meja: 6,4V
	//vhodna napetost zgornja meja: 14V, lahko več -> merkaj, če bo napetost vira pri odprtih sponka višja od te ne bo delal,
	//Izhodna napetost, fina nastavitev: 	-> naj bo default nimamo še upora
	//Parametri polnjenja: izklopi prechg, term in chg_tmr
	//nastavitev mppt: en_mppt = 0, za test
	//izklopi termično preverjanje:en_ts = 0, naprava zmeraj javla vredu stanje temperature baterije -> je že v init

	bq25756e_i2c_set_handle(i2c_h);
	bq25756e_init_handle(&DCDC_handle_t, 0x6A, 300, 10000, 15000, 4200, 36000);

	//ročno sestavljen init
	bq25756e_reset_registers(&DCDC_handle_t);	//ponastavi registre
	bq25756e_configure_watchdog_timer(&DCDC_handle_t, 0b00);	//izklopimo i2c watchdog
	// pazi, če kadarkoli izklopimo polnjenje lahko zjebe delovanje // bq25756e_disable_charge(&DCDC_handle_t);	//dokler niso vsi registri nastavljeni izklopimo polnjenje
	bq25756e_set_charge_voltage_limit(&DCDC_handle_t, 1566);	//tukaj fino nastavljamo izhodno napetost
	bq25756e_set_charge_current_limit(&DCDC_handle_t, 10000);	//nastavitev zgornje meje izhodnega toka
	bq25756e_set_input_current_limit(&DCDC_handle_t, 1500);		//nastavitev zgornje meje vhodnega toka
	bq25756e_set_input_voltage_dpm(&DCDC_handle_t, 6750);		//nastavitev spodnje meje vhodne napetosti
	bq25756e_configure_precharge_termination(&DCDC_handle_t, false, 0b00, false);	//polnjenje nastavljeno na CC dokler ne pride do nastavljene izhodne napetosti potem CV
	//bq25756e_configure_watchdog_timer(&DCDC_handle_t, 0b01);
	bq25756e_configure_charge_safety_timer(&DCDC_handle_t, false, 0b10, false);	//izklopimo timer (potrebene za razne litijeve celice)
	bq25756e_configure_watchdog_timer_reset(&DCDC_handle_t, true);	//ponastavimo watchdog timer, nastavitev ni več pomembna ker smo ga na začetku izklopili
	bq25756e_enable_pins(&DCDC_handle_t, false, true, true, false, false, false, true, false);	//nastavitev ichg, ilim, pg in stat pinov
	bq25756e_set_pfm_mode(&DCDC_handle_t, false);	//izklopimo pulse frequency modulation (uporaba misljena samo pri lažjih bremenitvah <2A)
	bq25756e_set_ts_pin_function(&DCDC_handle_t, false);	//izklopimo termično regulacijo za polnjenje
	bq25756e_configure_adc(&DCDC_handle_t, true, false, 0b10, false, false);	//nastavimo ADC za meritve
	bq25756e_enable_charge(&DCDC_handle_t);
	//zakomenitrano, iz previdnosti bq25756e_set_ce_pin(&DCDC_handle_t, false);	//izklopimo CE pin

	bq25756e_print_charger_config(&DCDC_handle_t, true);
	}
	//init ki ne deluje pravilno (#if 0 uporabljen namesto /**/)
#if 0
	BQ25756E_Config cfg = {
	        .chargeVoltageLimit        = 1536,  /* mV – FB regulation target    */
	        .chargeCurrentLimit        = 5000,  /* mA – fast-charge current      */
	        .inputCurrentDPMLimit      = 500, /* mA – input current DPM limit */
	        .inputVoltageDPMLimit      = 5000,  /* mV – input voltage DPM limit  */
	        .prechargeCurrentLimit     = 250,   /* mA                            */
	        .terminationCurrentLimit   = 250,   /* mA                            */
	        .terminationControlEnabled = false,
	        .fastChargeThreshold       = 0b11,  /* 71.4 % × VFB_REG                */
	        .prechargeControlEnabled   = false,
	        .topOffTimer               = 0b00,  /* disabled                      */
	        .watchdogTimer             = 0b01,  /* enabled on 40s                  */
	        .safetyTimerEnabled        = false,
	        .safetyTimer               = 0b00,
	        .safetyTimerSpeed          = false,
	        .constantVoltageTimer      = 0b0000,/* disabled                      */
	        .autoRechargeThreshold     = 0b00,  /* 93 % × VFB_REG                */
	        .watchdogTimerResetEnabled = true,
	        .CEPinEnabled              = true,
	        .ChargeBehaviorWatchdogExpired = true,
	        .highZModeEnabled          = false,
	        .batteryLoadEnabled        = false,
	        .chargeEnabled             = false,
	        .enableMPPT                = false,
	        .verbose                   = true,
	};

	bq25756e_init(&DCDC_handle_t, &cfg);
#endif

	//izklopimo vac load, nikjer ni opisan namen tega
	//bq25756e_configure_vac_load(&DCDC_handle_t, false);
}

uint16_t DCDC_MPPT_test(){
	//vklopi mppt in naredi sweep, ko je sweep opravljen vrne napetost pri kateri je bila zaznan mppt
	bq25756e_configure_mppt(&DCDC_handle_t, true, false, 0b11);
	while( 0x03 == (0x03 & bq25756e_get_charger_status2(&DCDC_handle_t))/*mppt detected*/){
		return bq25756e_get_vac_max_power_point_detected(&DCDC_handle_t);
	}
	return 0;
}

uint8_t DCDC_routine(	uint16_t *vac_mV, uint16_t *iac_mA,
						uint16_t *vbat_mV, uint16_t *ibat_mA,
						uint16_t *iset_mA,
						uint16_t low_iset, uint16_t max_iset){
	//*vac_mV -> napetost na vhodu
	//*iac_mA -> vhodni tok
	//*vbat_mV -> napetost na izhodu
	//*ibat_mA -> izhodni tok
	//*iset_mA -> trenutna meja vhodnega toka
	//low_iset -> najnižja nastavitev omejitve vhodnega toka
	//max_iset -> najvišja nastavitev omejitve vhodnega toka

	//preleti registre in preveri če je prišlo do napake
	*vac_mV = bq25756e_get_vac_adc(&DCDC_handle_t);
	*iac_mA = bq25756e_get_iac_adc(&DCDC_handle_t);
	*vbat_mV = bq25756e_get_vbat_adc(&DCDC_handle_t);
	*ibat_mA = bq25756e_get_ibat_adc(&DCDC_handle_t);

	//želimo da je prvi sunek toka kar se da majhen, in potem ramp up do maksimuma
	//preverimo če napetost na kondijih pade pod 11.5V, če ja dvignemo tok
	if(*vbat_mV < 11500){
		*iset_mA = DCDC_currentRamp(max_iset, 50, 50);
	}	else if (*vbat_mV > 11700){
		*iset_mA = DCDC_currentRamp(low_iset, 50, 5);
	}

	if(*vac_mV < 6500){
		return InputUV;
	} else if (*vac_mV > 14000){
		return InputOV;
	} else if (*iac_mA > 6000){
		return InputOC;
	} else if (*vbat_mV < 11000){
		/*
		//Včasih se polnjenje zašteka, rešimo tako da ciklamo onoff
		 DCDC_OnOff(0);
		 HAL_Delay(500);
		 DCDC_OnOff(1);
		 */
		return CapUV;
	} else if (*vbat_mV > 13000){
		return CapOV;
	} else if (0x01 & bq25756e_get_fault_status(&DCDC_handle_t)){
		return NapakaIC;
	} else {
		return VseOK;
	}
}

void DCDC_OnOff(uint8_t OnOff){
	//prižge(1) ali ugasne(0) charging
	OnOff ? bq25756e_enable_charge(&DCDC_handle_t) : bq25756e_disable_charge(&DCDC_handle_t);

}

uint16_t DCDC_currentRamp(uint16_t koncni_tok, uint16_t slope, uint32_t ramp_interval){
	//koncni_tok in slope mora biti deljiv s 50
#if 1
	//CurrentRamp, blocking mode, da ne obremenimo celice preveč sunkovito
	//NI NAREJENO: če ni večkratnik 50 zaokroži na najbližjo - potrebno dodati
	//najmanjši step je 50
	static uint16_t temp = 0;
	temp = bq25756e_get_input_current_dpm_limit(&DCDC_handle_t);
	if((koncni_tok > temp) && TIMUT_stopwatch_has_X_ms_passed(&stopwatch_ramp, ramp_interval)){
		//slope up
		temp += slope;
		bq25756e_set_input_current_limit(&DCDC_handle_t, temp);
		TIMUT_stopwatch_set_time_mark(&stopwatch_ramp);
		return temp;

	} else if ((koncni_tok < temp) && TIMUT_stopwatch_has_X_ms_passed(&stopwatch_ramp, ramp_interval)){
		//slope down
		temp -= slope;
		bq25756e_set_input_current_limit(&DCDC_handle_t, temp);
		TIMUT_stopwatch_set_time_mark(&stopwatch_ramp);
		return temp;

	} else if (koncni_tok == temp){
		//nastavitev koncana
		return temp;
	}

#endif
}

void DCDC_idle(void){
	//nastavi vhodni tok na 1A, mišljen med mirovanjem
	//DCDC_currentRamp(1000, 50);
	bq25756e_set_input_current_limit(&DCDC_handle_t, 1500);
}

void DCDC_race(void){

	//bq25756e_set_input_current_limit(&DCDC_handle_t, 5500);
	//nastavi vhodni tok na 6A, mišljen med dirko


	DCDC_currentRamp(6000, 100, 50);

	//tukaj bi lahko dodali še nastavitev spodnje meje napetosti čisto nakoncu lin. območja
	//primer: DCDC_InputVoltageLimit(DCDC_MPPT_test());
	//izklopimo mppt in vse ostale nepotrebne funkcije za čim boljšo učinkovitost
	//potrebno dodati
}

void DCDC_print_config(void){
	//preko serial komunikacije pošlje stanje vseh registrov na čipu
	bq25756e_print_charger_config(&DCDC_handle_t, false);
}

void DCDC_ADC_setup(void){
	//nastavimo adc za meritve
	bq25756e_configure_adc(&DCDC_handle_t, true, false, 0b10, true, true);
	bq25756e_configure_adc_channel(&DCDC_handle_t, true, true, true, true, false, false);
}

void DCDC_reg_reset(void){
	//ponastavitev registrov na čipu
	bq25756e_reset_registers(&DCDC_handle_t);
}

void DCDC_InputVoltageLimit(uint16_t input_voltage){
	//spodnja meja input voltage lahko nastavimo med 4200 in 36000 mV
	bq25756e_set_input_voltage_dpm(&DCDC_handle_t, input_voltage);
}

void DCDC_precharge_enable(void){
	//bq25756e_configure_precharge_termination(&DCDC_handle_t, false, 0b00, true);
	bq25756e_configure_gate_driver_dead_time(&DCDC_handle_t, 0b11, 0b11);
}

void DCDC_Purge(void){
	//Purganje na osnovi pretečenega časa
	static uint8_t purging = 0;
	if(TIMUT_stopwatch_has_X_ms_passed(&stopwatch_purge, MIN_PURGE_PERIOD)){
		bq25756e_enable_pins(&DCDC_handle_t, false, true, true, false, false, false, false, false);
		TIMUT_stopwatch_set_time_mark(&stopwatch_purge);
		purging = 1;
	}
	if(purging && TIMUT_stopwatch_has_X_ms_passed(&stopwatch_purge, PURGE_LENGTH)){
		bq25756e_enable_pins(&DCDC_handle_t, false, true, true, false, false, false, true, false);
		TIMUT_stopwatch_set_time_mark(&stopwatch_purge);
		purging = 0;
	}
}

void DCDC_get_measurements(uint16_t *vac_mV, uint16_t *iac_mA,
                            uint16_t *vbat_mV, uint16_t *ibat_mA)
{
    *vac_mV  = bq25756e_get_vac_adc(&DCDC_handle_t);
    *iac_mA  = bq25756e_get_iac_adc(&DCDC_handle_t);
    *vbat_mV = bq25756e_get_vbat_adc(&DCDC_handle_t);
    *ibat_mA = bq25756e_get_ibat_adc(&DCDC_handle_t);
}

void DCDC_Purge2(void){
	//1. pristop: glede na dano karakteristiko celice, vpišemo pogoje za purge
	//2. pristop: predpostavimo da je celica ob prvem zagonu v takem stanju da za določeno nap. zagotovi naziven tok....
	//3. pristop: iz testiranja vemo da naj bi celica obremenjenemu motorju po daljsem času zagotovila zadosti toka, tudi da se kondenzatorji napolnejo nazaj, torej purge naredimo vsakič ko napetost kondijev pade pod določen nivo

	static uint8_t purging = 0;

	if(TIMUT_stopwatch_has_X_ms_passed(&stopwatch_purge, MIN_PURGE_PERIOD)){
		if(bq25756e_get_vac_adc(&DCDC_handle_t) < 7500){
			if(bq25756e_get_iac_adc(&DCDC_handle_t) < 4000){
				bq25756e_enable_pins(&DCDC_handle_t, false, true, true, false, false, false, false, false);
				purging = 1;
				TIMUT_stopwatch_set_time_mark(&stopwatch_purge);
			}
		}
	} else if (purging && TIMUT_stopwatch_has_X_ms_passed(&stopwatch_purge, PURGE_LENGTH)){
		bq25756e_enable_pins(&DCDC_handle_t, false, true, true, false, false, false, true, false);
		purging = 0;
		TIMUT_stopwatch_set_time_mark(&stopwatch_purge);
	}
}


