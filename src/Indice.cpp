/*
    FunshiEngineSceneSerialization - Formato de escena de FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.

    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi/escena/Indice.h"

#include <cstddef>
#include <stdexcept>

namespace funshi::escena {

namespace {

class Lineas {
public:
    explicit Lineas(const std::string& texto) {
        std::size_t inicio = 0;
        while (inicio < texto.size()) {
            std::size_t fin = texto.find('\n', inicio);
            if (fin == std::string::npos) fin = texto.size();
            std::string linea = texto.substr(inicio, fin - inicio);
            // Mismo criterio que getlineLimpio del motor: sin el \r final de un
            // indice escrito en Windows.
            if (!linea.empty() && linea.back() == '\r') linea.pop_back();
            lineas_.push_back(std::move(linea));
            inicio = fin + 1;
        }
    }
    bool siguiente(std::string& linea) {
        if (pos_ >= lineas_.size()) return false;
        linea = lineas_[pos_++];
        return true;
    }
    std::size_t posicion() const { return pos_; }
    void volver(std::size_t pos) { pos_ = pos; }

private:
    std::vector<std::string> lineas_;
    std::size_t pos_ = 0;
};

bool idDesdeLinea(const std::string& linea, std::int32_t& id) {
    const std::size_t barra = linea.find_last_of("/\\");
    const std::string nombre = barra == std::string::npos ? linea : linea.substr(barra + 1);
    const std::size_t marcador = nombre.find("ObjectN");
    if (marcador == std::string::npos) return false;
    std::string texto = nombre.substr(marcador + 7);
    const std::size_t finDb = texto.find(".db");
    if (finDb == std::string::npos || finDb != texto.size() - 3) return false;
    texto.erase(finDb);
    std::size_t inicio = (!texto.empty() && texto[0] == '-') ? 1 : 0;
    if (inicio >= texto.size()) return false;
    for (std::size_t i = inicio; i < texto.size(); ++i)
        if (texto[i] < '0' || texto[i] > '9') return false;
    try {
        id = static_cast<std::int32_t>(std::stoi(texto));
    } catch (const std::exception&) {
        return false;
    }
    return true;
}

void saltarBloqueHijos(Lineas& lineas) {
    const std::size_t tras = lineas.posicion();
    std::string marcador;
    if (!lineas.siguiente(marcador)) return;
    if (marcador != "=>") {
        lineas.volver(tras);
        return;
    }
    int profundidad = 1;
    while (profundidad > 0 && lineas.siguiente(marcador)) {
        if (marcador == "=>") ++profundidad;
        else if (marcador == "<=") --profundidad;
    }
}

// Port de SceneSerializer::loadPreOrder.
void leerNivel(Lineas& lineas, std::vector<Nodo>& destino, bool esRaiz, Indice& indice) {
    std::string linea;
    while (lineas.siguiente(linea)) {
        if (linea.empty()) continue;
        if (linea.rfind("# FUNSHI_SCENE_VERSION ", 0) == 0) {
            try {
                const int v = std::stoi(linea.substr(23));
                if (v >= 1) indice.version = v;
            } catch (const std::exception&) {
            }
            continue;
        }
        if (linea == "<=") return;
        if (linea == "=>") continue;
        std::int32_t id = 0;
        if (!idDesdeLinea(linea, id)) {
            indice.avisos.push_back("linea invalida en el indice: '" + linea + "'");
            saltarBloqueHijos(lineas);
            continue;
        }
        if (!esRaiz && id == 0) {
            indice.avisos.push_back("hijo con id 0 en el indice: '" + linea + "'");
            saltarBloqueHijos(lineas);
            continue;
        }
        destino.push_back(Nodo{id, {}});
        const std::size_t posMarcador = lineas.posicion();
        std::string marcador;
        if (!lineas.siguiente(marcador)) return;
        if (marcador.empty()) {
            lineas.volver(posMarcador);
            continue;
        }
        if (marcador == "=>") {
            leerNivel(lineas, destino.back().hijos, false, indice);
            continue;
        }
        if (marcador == "<=") return;
        lineas.volver(posMarcador);
    }
}

void escribirNodo(const Nodo& nodo, std::string& salida) {
    salida += "ObjectN" + std::to_string(nodo.id) + ".db\n";
    if (nodo.hijos.empty()) return;
    salida += "=>\n";
    for (const Nodo& hijo : nodo.hijos) escribirNodo(hijo, salida);
    salida += "<=\n";
}

}  // namespace

Indice leerIndice(const std::string& texto) {
    Indice indice;
    Lineas lineas(texto);
    leerNivel(lineas, indice.raices, true, indice);
    return indice;
}

std::string escribirIndice(const std::vector<Nodo>& raices, int version) {
    std::string salida;
    if (version >= 2 && !raices.empty()) {
        salida += "# FUNSHI_SCENE_VERSION " + std::to_string(version) + "\n";
    }
    for (const Nodo& raiz : raices) escribirNodo(raiz, salida);
    return salida;
}

}  // namespace funshi::escena
