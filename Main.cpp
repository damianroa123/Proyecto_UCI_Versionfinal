#include <iostream>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <iomanip>

#include "libs/SalaUCI.h"
#include "libs/Configuracion.h"
#include "libs/Paciente.h"

using namespace std;

    // --- 1. Evita los memory leaks 

    void liberarSala(SalaUCI* s) {
        if (!s) return;
        for (int i = 0; i < s->numMaquinas; i++) {
            for (unsigned int j = 0; j < s->maquinas[i].numMediciones; j++) { // Bucle anidado (Entrar en cada máquina para revisar sus mediciones individuales)
                delete[] s->maquinas[i].mediciones[j].lecturas; // Accede a la medición específica j de la máquina i y llega al arreglo de lecturas.
            }
            delete[] s->maquinas[i].mediciones; // sin los corchetes [], solo se liberaría el primer elemento del arreglo, dejando el resto en la memoria y causando una fuga de datos.
// Si borraras mediciones antes que las lecturas, perderías el puntero a las lecturas y ya no podrías liberarlas, dejando "basura" en la RAM
        }
        delete[] s->maquinas; // Después de limpiar el contenido de todas las máquinas (sus mediciones y lecturas), se libera el arreglo que contiene los objetos MaquinaUCI de la sala
        delete s; 
    }
// El código libera la memoria de adentro hacia afuera: primero las lecturas, luego las mediciones, luego las máquinas y finalmente la sala

const char* buscarNombrePaciente(const char* idBuscado, ArchivosPacientes& ap) {
    static char nombreCompleto[120]; 
    for (unsigned int i = 0; i < ap.numPacientes; i++) {
        if (strncmp(ap.pacientes[i].id, idBuscado, 10) == 0) {
            strcpy(nombreCompleto, ap.pacientes[i].nombres);
            strcat(nombreCompleto, " ");
            strcat(nombreCompleto, ap.pacientes[i].apellidos);
            return nombreCompleto;
        }
    }
    return "No Registrado";
}

// --- 2. CARGA DINÁMICA CON CRECIMIENTO (OPCIÓN 1) ---
Configuracion* cargarConfig(const char* path, int& nC) {
    ifstream f(path);
    if (!f) return nullptr;
    int capacidad = 5;
    Configuracion* c = new Configuracion[capacidad];
    nC = 0; string linea;
    while (getline(f, linea)) {
        if (linea.empty() || linea[0] == '#') continue;
        if (nC >= capacidad) {
            capacidad *= 2;
            Configuracion* nuevo = new Configuracion[capacidad];
            for(int i=0; i<nC; i++) nuevo[i] = c[i];
            delete[] c; c = nuevo;
        }
        size_t p1 = linea.find(','), p2 = linea.find(',', p1 + 1);
        if (p1 != string::npos && p2 != string::npos) {
            strncpy(c[nC].tipo, linea.substr(0, p1).c_str(), 9);
            c[nC].min = stod(linea.substr(p1 + 1, p2 - p1 - 1));
            c[nC].max = stod(linea.substr(p2 + 1));
            nC++;
        }
    }
    f.close(); return c;
}

void cargarPacientes(ArchivosPacientes& ap, const char* path) {
    ifstream f(path);
    if (!f) return;
    int capacidad = 10;
    ap.pacientes = new Paciente[capacidad];
    ap.numPacientes = 0; string linea;
    while (getline(f, linea)) {
        if (linea.empty()) continue;
        if (ap.numPacientes >= (unsigned int)capacidad) {
            capacidad *= 2;
            Paciente* nuevo = new Paciente[capacidad];
            for (unsigned int i = 0; i < ap.numPacientes; i++) nuevo[i] = ap.pacientes[i];
            delete[] ap.pacientes; ap.pacientes = nuevo;
        }
        char buffer[256]; strncpy(buffer, linea.c_str(), 255);
        char* token = strtok(buffer, ";");
        if (token) {
            strncpy(ap.pacientes[ap.numPacientes].id, token, 11);
            strtok(NULL, ";"); strtok(NULL, ";");
            char* nom = strtok(NULL, ";"); char* ape = strtok(NULL, ";");
            if (nom) strncpy(ap.pacientes[ap.numPacientes].nombres, nom, 49);
            if (ape) strncpy(ap.pacientes[ap.numPacientes].apellidos, ape, 49);
            ap.numPacientes++;
        }
    }
    f.close();
}

// --- 3. LECTURA BINARIA BSF (OPCIÓN 2) ---
SalaUCI* leerBSF(const char* path) {
    ifstream f(path, ios::binary);
    if (!f) return nullptr;
    SalaUCI* s = new SalaUCI;
    f.read((char*)&s->id, 1);
    f.read((char*)&s->numMaquinas, 1);
    s->maquinas = new MaquinaUCI[s->numMaquinas];
    for (int i = 0; i < s->numMaquinas; i++) {
        f.read((char*)&s->maquinas[i].id, 1);
        uint32_t nMed; f.read((char*)&nMed, 4);
        s->maquinas[i].numMediciones = nMed;
        s->maquinas[i].mediciones = new Medicion[nMed];
        for (uint32_t j = 0; j < nMed; j++) {
            Medicion& m = s->maquinas[i].mediciones[j];
            f.read(m.idPaciente, 11); m.idPaciente[11] = '\0';
            f.read(m.fechaHora, 24); m.fechaHora[24] = '\0';
            uint32_t nLec; f.read((char*)&nLec, 4);
            m.numLecturas = nLec;
            m.lecturas = new Lectura[nLec];
            for (uint32_t k = 0; k < nLec; k++) {
                f.read(&m.lecturas[k].tipo, 1);
                if (m.lecturas[k].tipo == 'P') {
                    f.read((char*)&m.lecturas[k].sis, 4);
                    f.read((char*)&m.lecturas[k].dia, 4);
                } else {
                    f.read((char*)&m.lecturas[k].valorD, 8);
                }
            }
        }
    }
    f.close(); return s;
}

// --- 4. REPORTE MÉDICO PERSONALIZADO (OPCIÓN 3) ---
void generarReporte(SalaUCI* s, Configuracion* c, int nC, ArchivosPacientes& ap) {
    if (!s || !c || !ap.pacientes) { cout << "[!] Cargue datos maestros y binarios.\n"; return; }
    cout << "\n" << setfill('=') << setw(85) << "" << endl;
    cout << " REPORTE INTEGRAL DE ANOMALIAS - SALA #" << (int)s->id << endl;
    cout << setfill('=') << setw(85) << "" << setfill(' ') << endl;

    for (int i = 0; i < s->numMaquinas; i++) {
        for (unsigned int j = 0; j < s->maquinas[i].numMediciones; j++) {
            Medicion& m = s->maquinas[i].mediciones[j];
            const char* nombre = buscarNombrePaciente(m.idPaciente, ap);
            
            for (unsigned int k = 0; k < m.numLecturas; k++) {
                Lectura& l = m.lecturas[k];
                for (int ic = 0; ic < nC; ic++) {
                    if (l.tipo == c[ic].tipo[0]) {
                        bool alerta = false; double val = 0;
                        if (l.tipo == 'P') {
                            if (strstr(c[ic].tipo, "SIS") && (l.sis < c[ic].min || l.sis > c[ic].max)) { alerta = true; val = l.sis; }
                            else if (strstr(c[ic].tipo, "DIA") && (l.dia < c[ic].min || l.dia > c[ic].max)) { alerta = true; val = l.dia; }
                        } else if (l.valorD < c[ic].min || l.valorD > c[ic].max) {
                            alerta = true; val = l.valorD;
                        }

                        if (alerta) {
                            // DIFERENCIACIÓN DE MENSAJES SEGÚN TIPO
                            string prefijo = (l.tipo == 'E') ? "[ALERTA CARDIACA]" : "[ALERTA VITAL   ]";
                            
                            cout << prefijo << " | " << left << setw(22) << nombre 
                                 << " | " << l.tipo << ": " << setw(6) << fixed << setprecision(2) << val 
                                 << " | " << m.fechaHora << endl;
                        }
                    }
                }
            }
        }
    }
}

// --- 5. ESTADÍSTICAS Y EXPORTACIÓN (OPCIONES 4 Y 5) ---
void verEstadisticas(SalaUCI* s) {
    if (!s) return;
    double sumaT = 0; int contT = 0;
    for (int i = 0; i < s->numMaquinas; i++) {
        for (unsigned int j = 0; j < s->maquinas[i].numMediciones; j++) {
            for (unsigned int k = 0; k < s->maquinas[i].mediciones[j].numLecturas; k++) {
                if (s->maquinas[i].mediciones[j].lecturas[k].tipo == 'T') {
                    sumaT += s->maquinas[i].mediciones[j].lecturas[k].valorD;
                    contT++;
                }
            }
        }
    }
    cout << "\n--- RESUMEN UCI ---\n";
    if (contT > 0) cout << "Temperatura promedio: " << (sumaT/contT) << " C" << endl;
}

void exportarECG(SalaUCI* s) {
    if (!s) return;
    ofstream f("ecg_anomalias.dat", ios::binary);
    f.write((char*)&s->id, 1);
    cout << "[OK] Datos exportados a 'ecg_anomalias.dat'\n";
    f.close();
}

// --- MAIN (6 OPCIONES) ---
int main() {
    Configuracion* configs = nullptr; int nC = 0;
    ArchivosPacientes pacs = {0, nullptr};
    SalaUCI* sala = nullptr;
    int opcion;

    do {
        cout << "\n--- MONITOR UCI JAAVERIANA ---\n";
        cout << "1. Cargar Maestros\n2. Cargar Binario\n3. Reporte de Alertas\n";
        cout << "4. Estadisticas\n5. Exportar ECG\n6. Salir\n>> ";
        if (!(cin >> opcion)) { cin.clear(); cin.ignore(1000, '\n'); continue; }

        switch(opcion) {
            case 1:
                configs = cargarConfig("data/configuracion.txt", nC);
                cargarPacientes(pacs, "data/pacientes.csv");
                if (configs && pacs.pacientes) cout << "[OK] Maestros cargados dinamicamente.\n";
                break;
            case 2:
                if (sala) liberarSala(sala);
                sala = leerBSF("patient_readings_simulation.bsf");
                if (sala) cout << "[OK] Binario procesado.\n";
                break;
            case 3: generarReporte(sala, configs, nC, pacs); break;
            case 4: verEstadisticas(sala); break;
            case 5: exportarECG(sala); break;
        }
    } while (opcion != 6);

    liberarSala(sala);
    delete[] configs;
    delete[] pacs.pacientes;
    return 0;
}