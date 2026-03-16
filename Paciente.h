#ifndef PACIENTE_H
#define PACIENTE_H
struct Paciente {
    char id[12];
    char tipoDoc[10]; char documento[20];
    char nombres[50]; char apellidos[50];
    char fechaNac[12]; char telefono[20];
    char email[61]; char tipoSangre[5];
    char entidadSalud[50]; char medicinaPrepagada[50];
};
struct ArchivosPacientes {
    unsigned int numPacientes;
    Paciente* pacientes;
};
#endif