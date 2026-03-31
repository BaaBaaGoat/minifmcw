#include "stdint.h"
void radar_parse_init();
void radar_parse();

extern float dist_filted;
extern uint8_t signal_quality;
extern uint8_t radar_result_ready;