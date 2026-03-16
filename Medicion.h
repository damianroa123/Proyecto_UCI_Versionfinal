#ifndef MEDICION_H
#define MEDICION_H
#include "Lectura.h"
struct Medicion {
    char idPaciente[12]; 
    char fechaHora[25];  
    unsigned int numLecturas; 
    Lectura* lecturas;
};
#endif