/*
 * opravki.c
 *
 *  Created on: Dec 23, 2026
 *      Author: uporabnik
 */


#include "opravki.h"

////////////////////////////////DCDC pizdarije
//DCDC task
/*
 * preveri če so podatki na čipu enaki kot želeni,
 * funkcijo naj bi klical prej kot vsake 40s, zaradi watchdoga
 * podaš mu notri strukt, z podatki katerimi želiš da so zapisani,
 * vrne ti kaj prebere iz čipa
 */

bq25756e_r DCDC_task(bq25756e_w *write){
	uint8_t sprememba = 0;
	bq25756e_r trenutna;
	//read current state into local struct
	bq25756e_read(&trenutna);

	//check current state vs write
	if(!bq25756e_check(&trenutna, write)){ // naredi DCDC_check funkcijo, ki primerja structa
		//če se tren. stanje ne ujema zapiši pravilno stanje notri
		bq25756e_write(write);
		//naredi DCDC_write funkcijo, ki zapiše celoten struct
		sprememba = 1;
	}

	//preveri če si kaj spremenu od branja, če nisi lahko direkt return
	if(sprememba == 0) {
		return trenutna;
	} else {
		//preberi šeenkrat
		bq25756e_read(&trenutna);
	}

	return trenutna;
}
//DCDC_kurbl
/*
 * Preveri povezavo z čipom ob zagonu
 * vrne 0 če vse štima
 */

uint8_t DCDC_kurbl(I2C_HandleTypeDef *hi2c){
    if (hi2c == NULL)
        return 1;
    if (bq25756e_init(hi2c) != HAL_OK)
        return 1;
    if (bq25756e_is_connected())
        return 0;
    return 1;
}

////////////////////////////////////////////////
//Ventili
void Ventil_purge(/*dodaj notri*/){

	//osnutek stare funkcije, predelaj
	//preveri koliko časa je minilo, reagira
	//časi nastavljivi preko telemetrije
	//letos 3 ventili?

	//PURGE
	//Purganje na osnovi pretečenega časa

	static uint8_t purging = 0;

	//ta nesme bit tu pomojem, verjetno daj v main? ali pa v .h
	stopwatch_handle_t stopwatch1;
	////

	if(TIMUT_stopwatch_has_X_ms_passed(&stopwatch1, purge_period_ms)){
		HAL_GPIO_WritePin(purge_valve_GPIO_Port, purge_valve_Pin, GPIO_PIN_SET);
		TIMUT_stopwatch_set_time_mark(&stopwatch1);
		purging = 1;
	}
	if(purging && TIMUT_stopwatch_has_X_ms_passed(&stopwatch1, purge_time_ms)){
		HAL_GPIO_WritePin(purge_valve_GPIO_Port, purge_valve_Pin, GPIO_PIN_RESET);
		TIMUT_stopwatch_set_time_mark(&stopwatch1);
		purging = 0;
	}
}

////////////////////////////////////////////////
//Ventilatorja
/*
 * regulacija 2 ventialtorjev?
 * ali potrebujemo 2 consko merjenje temperature
 * lahko tudi oba ventilatorja žgemo na isto(kot lani)
 */



//stara fukncija, narejena za 1 ventilator
uint8_t fan_speed(uint8_t temp_celica, uint8_t min_pwm, uint8_t max_pwm, uint8_t target_temp){
	static uint8_t slope = 1;
	static uint8_t fan_pwm = 0;
	static uint32_t ramp_interval = 40;	//20
	static uint8_t min_hys = 40;
	static uint8_t max_hys = 0;
	min_hys = target_temp;
	max_hys = target_temp;


	if((temp_celica > max_hys) && (fan_pwm != max_pwm) && TIMUT_stopwatch_has_X_ms_passed(&stopwatch_fan, ramp_interval)){
		//ramp-up fan
		fan_pwm += slope;
		TIMUT_stopwatch_set_time_mark(&stopwatch_fan);

	} else if ((temp_celica < min_hys) && (fan_pwm != min_pwm) && TIMUT_stopwatch_has_X_ms_passed(&stopwatch_fan, ramp_interval)){
		//ramp_down fan
		fan_pwm -= slope;
		TIMUT_stopwatch_set_time_mark(&stopwatch_fan);
	}

	  uint16_t ccr2_fan = (uint16_t)(2000L * fan_pwm / 100);
	  __HAL_TIM_SET_COMPARE(&htim15, TIM_CHANNEL_2, ccr2_fan);

	return fan_pwm;
}

////////////////////////////////////////////////
//beri ir senzor funkcija


////////////////////////////////////////////////
//beri tlačni senzor fukncija


////////////////////////////////////////////////
//beri senzor vlage funkcija


////////////////////////////////////////////////
//beri ntc upor funkcija


////////////////////////////////////////////////
//beri napetosti preko adc-jev funkcija


////////////////////////////////////////////////
//kaj dogaja CAN?


////////////////////////////////////////////////
//kaj dogaja NRF?
//pošlje podatke iz senzorjev
//prebere prejete podatke


////////////////////////////////////////////////
//kaj dogaja usb?
//debug output al neki, lahko tudi neke osnovne komande ala številčnica?
