#ifndef MAQUINA_UCI_H
#define MAQUINA_UCI_H
#include "Medicion.h"
struct MaquinaUCI {
    unsigned char id; 
    unsigned int numMediciones;
    Medicion* mediciones;
};
#endif