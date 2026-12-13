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
#include <fstream>
#include <set>

#include "Ayuda.h"
#include "Prueba.h"
#include "funshi/escena/Escena.h"
#include "funshi/escena/Escenas.h"

namespace esc = funshi::escena;
using namespace funshi::escena::escenas;

namespace {

void escribirTexto(const std::filesystem::path& ruta, const std::string& texto) {
    std::ofstream f(ruta, std::ios::trunc);
    f << texto;
}

}  // namespace

PRUEBA(escenas_indice_por_defecto) {
    const Indice i = porDefecto();
    VERIFICAR_IGUAL(i.escenas.size(), 1u);
    VERIFICAR_IGUAL(i.escenas[0].prefijo, std::string(kPrefijoPrincipal));
    VERIFICAR_IGUAL(i.inicial, i.escenas[0].id);
    VERIFICAR_IGUAL(rutaIndice("/p/Memory"), std::string("/p/Memory/Escenas.json"));
    // La escena principal usa las rutas de siempre.
    VERIFICAR_IGUAL(esc::RutasEscena::desdePrefijo("/p/Memory", i.escenas[0].prefijo).indice(),
                    esc::RutasEscena::desdeMemoria("/p/Memory").indice());
}

PRUEBA(escenas_crear_renombrar_borrar) {
    std::string error;
    Indice i = porDefecto();
    Entrada nivel;
    VERIFICAR(crear(i, "  Nivel 2 ", nivel, error));
    VERIFICAR_IGUAL(nivel.nombre, std::string("Nivel 2"));
    VERIFICAR_IGUAL(nivel.prefijo, prefijoPara(nivel.id));
    Entrada otra;
    VERIFICAR(!crear(i, "nivel 2", otra, error));
    VERIFICAR(!crear(i, "a/b", otra, error));
    VERIFICAR(!crear(i, "   ", otra, error));
    VERIFICAR(buscarPorNombre(i, "NIVEL 2") != nullptr);
    VERIFICAR(renombrar(i, nivel.id, "Nivel 2", error));
    VERIFICAR(!renombrar(i, nivel.id, "Principal", error));
    VERIFICAR(renombrar(i, nivel.id, "Cueva", error));
    VERIFICAR_IGUAL(buscarPorId(i, nivel.id)->prefijo, nivel.prefijo);
    VERIFICAR(marcarInicial(i, nivel.id, error));
    VERIFICAR_IGUAL(inicial(i).id, nivel.id);
    VERIFICAR(borrar(i, nivel.id, error));
    VERIFICAR_IGUAL(i.inicial, std::string(kIdPrincipal));
    VERIFICAR(!borrar(i, kIdPrincipal, error));
    VERIFICAR(!error.empty());
    std::set<std::string> ids;
    for (int n = 0; n < 200; ++n) ids.insert(generarId(i));
    VERIFICAR(ids.size() > 190);
}

PRUEBA(escenas_disco_ida_y_vuelta_y_rechazos) {
    ayuda::CarpetaTemporal tmp;
    const std::string memory = tmp.str() + "/Memory";
    const std::string ruta = rutaIndice(memory);
    std::string error;

    Indice leido;
    VERIFICAR(leer(ruta, leido, error));
    VERIFICAR_IGUAL(leido.escenas.size(), 1u);

    Indice i = porDefecto();
    Entrada menu;
    VERIFICAR(crear(i, "Menu", menu, error));
    VERIFICAR(marcarInicial(i, menu.id, error));
    VERIFICAR(escribir(ruta, i, error));
    VERIFICAR(!std::filesystem::exists(ruta + ".tmp"));
    VERIFICAR(leer(ruta, leido, error));
    VERIFICAR_IGUAL(leido.escenas.size(), 2u);
    VERIFICAR_IGUAL(leido.inicial, menu.id);

    escribirTexto(ruta, "{ roto");
    VERIFICAR(!leer(ruta, leido, error));
    escribirTexto(ruta, R"({"version": 9, "escenas": [{"id":"a","nombre":"A","prefijo":"Binarios/Scene"}]})");
    VERIFICAR(!leer(ruta, leido, error));
    escribirTexto(ruta, R"({"version": 1, "escenas": [{"id":"a","nombre":"A","prefijo":"../fuera/Scene"}]})");
    VERIFICAR(!leer(ruta, leido, error));
    escribirTexto(ruta, R"({"version": 1, "inicial": "zzz", "escenas": [{"id":"a","nombre":"A","prefijo":"Binarios/Scene"}]})");
    VERIFICAR(leer(ruta, leido, error));
    VERIFICAR_IGUAL(leido.inicial, std::string("a"));
}

PRUEBA(escenas_una_escena_nueva_se_guarda_aparte) {
    ayuda::CarpetaTemporal tmp;
    const std::string memory = tmp.str() + "/Memory";
    std::string error;
    Indice i = porDefecto();
    Entrada nivel;
    VERIFICAR(crear(i, "Nivel", nivel, error));
    const esc::RutasEscena rutas = esc::RutasEscena::desdePrefijo(memory, nivel.prefijo);
    VERIFICAR(rutas.indice() != esc::RutasEscena::desdeMemoria(memory).indice());
    std::filesystem::create_directories(rutas.directorioObjetos());
    esc::Escena e = esc::Escena::nueva();
    VERIFICAR(e.guardar(rutas).ok());
    VERIFICAR(std::filesystem::exists(rutas.indice()));
    VERIFICAR(!std::filesystem::exists(esc::RutasEscena::desdeMemoria(memory).indice()));
}
