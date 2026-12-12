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
// Escenas escritas por el motor real (FunshiEngineOpenGL). Cada carpeta de
// tests/fixtures es una carpeta Memory de un proyecto. La biblioteca tiene que
// leerlas sin avisos y, al volver a guardarlas sin cambios, dejar los mismos
// bytes que escribio el motor.
//
// Las escenas las genera tests/motor/GenerarEscenas.cpp en el CI, compilado
// contra el motor. La variable de entorno FUNSHI_ESCENA_FIXTURES apunta a la
// carpeta generada; sin ella se usa tests/fixtures. Cada caso puede traer
// raiz_assets.txt con la raiz de assets con que se guardo el manifiesto, y los
// objetos "Def_<Tipo>" llevan ese componente recien construido por el motor.

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

#include "Ayuda.h"
#include "Prueba.h"
#include "funshi/escena/Escena.h"
#include "funshi/escena/Json.h"

using namespace funshi::escena;
namespace fs = std::filesystem;

namespace {

Bytes leer(const fs::path& p) {
    Bytes b;
    leerArchivo(p.u8string(), b);
    return b;
}

void copiarArbol(const fs::path& origen, const fs::path& destino) {
    fs::create_directories(destino);
    fs::copy(origen, destino, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
}

std::string hex(const Bytes& b, std::size_t desde, std::size_t hasta) {
    static const char* d = "0123456789abcdef";
    std::string s;
    for (std::size_t i = desde; i < hasta && i < b.size(); ++i) {
        const auto v = static_cast<unsigned char>(b[i]);
        s += d[v >> 4];
        s += d[v & 15];
        s += ' ';
    }
    return s;
}

// Primer byte distinto, con contexto, para entender el fallo desde el log.
std::string diferencia(const Bytes& motor, const Bytes& biblioteca) {
    std::size_t i = 0;
    while (i < motor.size() && i < biblioteca.size() && motor[i] == biblioteca[i]) ++i;
    const std::size_t desde = i > 24 ? i - 24 : 0;
    return "  tamanos: motor " + std::to_string(motor.size()) + ", biblioteca " +
           std::to_string(biblioteca.size()) + "; primer byte distinto: " + std::to_string(i) +
           "\n  motor:      " + hex(motor, desde, i + 40) + "\n  biblioteca: " + hex(biblioteca, desde, i + 40);
}

fs::path carpetaFixtures() {
    if (const char* env = std::getenv("FUNSHI_ESCENA_FIXTURES"); env && *env) return fs::u8path(env);
    return fs::u8path(FUNSHI_ESCENA_FIXTURES);
}

std::string raizAssetsDe(const fs::path& caso) {
    std::ifstream in(caso / "raiz_assets.txt", std::ios::binary);
    if (!in) return {};
    std::string raiz((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    while (!raiz.empty() && (raiz.back() == '\n' || raiz.back() == '\r')) raiz.pop_back();
    return raiz;
}

// Compara cada objeto "Def_<Tipo>" con el componente por defecto de la
// biblioteca. Devuelve cuantos objetos asi encontro.
int compararPorDefecto(const std::string& caso, const Escena& escena) {
    int vistos = 0;
    for (std::int32_t id : escena.ids()) {
        const NodoEscena* nodo = escena.buscar(id);
        if (!nodo) continue;
        const std::string nombre = nodo->objeto.nombre();
        if (nombre.rfind("Def_", 0) != 0) continue;
        ++vistos;
        const std::string tipo = nombre.substr(4);
        Componente esperado{tipo, {}};
        if (!componentePorDefecto(tipo, esperado.datos)) {
            prueba::fallar(__FILE__, __LINE__, caso + ": tipo desconocido " + tipo);
            continue;
        }
        const Componente* real = nodo->objeto.buscar(tipo);
        if (!real) {
            prueba::fallar(__FILE__, __LINE__, caso + ": " + nombre + " no tiene " + tipo);
            continue;
        }
        const auto jsonReal = componenteAJson(*real);
        const auto jsonEsperado = componenteAJson(esperado);
        if (jsonReal != jsonEsperado)
            prueba::fallar(__FILE__, __LINE__,
                           caso + ": " + tipo + " por defecto difiere\n  motor:      " + jsonReal.dump() +
                               "\n  biblioteca: " + jsonEsperado.dump());
    }
    return vistos;
}

}  // namespace

PRUEBA(fixtures_del_motor) {
    const fs::path raiz = carpetaFixtures();
    const bool exigidas = std::getenv("FUNSHI_ESCENA_FIXTURES") != nullptr;
    std::error_code ec;
    if (!fs::is_directory(raiz, ec)) {
        if (exigidas) prueba::fallar(__FILE__, __LINE__, "no existe la carpeta de fixtures " + raiz.u8string());
        return;
    }
    int casos = 0;
    int defectos = 0;
    for (const auto& entrada : fs::directory_iterator(raiz)) {
        if (!entrada.is_directory()) continue;
        const std::string nombre = entrada.path().filename().u8string();
        const fs::path memoria = entrada.path() / "Memory";
        if (!fs::is_directory(memoria)) continue;
        ++casos;

        ayuda::CarpetaTemporal copia;
        copiarArbol(memoria, copia.ruta());
        const RutasEscena rutas = RutasEscena::desdeMemoria(copia.str());
        OpcionesEscena opciones;
        opciones.raizAssets = raizAssetsDe(entrada.path());
        Resultado<Escena> escena = Escena::cargar(rutas, opciones);
        if (!escena.ok()) {
            prueba::fallar(__FILE__, __LINE__, nombre + ": " + escena.error());
            continue;
        }
        for (const std::string& aviso : escena->avisos())
            prueba::fallar(__FILE__, __LINE__, nombre + ": " + aviso);

        defectos += compararPorDefecto(nombre, *escena);

        VERIFICAR_OK(escena->guardar(rutas));
        const RutasEscena originales = RutasEscena::desdeMemoria(memoria.u8string());
        for (std::int32_t id : escena->ids()) {
            const Bytes nuevo = leer(rutas.objeto(id));
            const Bytes original = leer(originales.objeto(id));
            if (nuevo != original) {
                const NodoEscena* nodo = escena->buscar(id);
                prueba::fallar(__FILE__, __LINE__,
                               nombre + ": ObjectN" + std::to_string(id) + ".db cambio\n" +
                                   diferencia(original, nuevo) + "\n  objeto: " +
                                   (nodo ? objetoAJson(nodo->objeto).dump() : std::string("?")));
            }
        }
        if (leer(rutas.indice()) != leer(originales.indice()))
            prueba::fallar(__FILE__, __LINE__, nombre + ": el indice cambio");
        if (fs::exists(originales.manifiesto()) && leer(rutas.manifiesto()) != leer(originales.manifiesto()))
            prueba::fallar(__FILE__, __LINE__, nombre + ": el manifiesto cambio");
    }
    if (exigidas && casos == 0) prueba::fallar(__FILE__, __LINE__, "no hay escenas en " + raiz.u8string());
    if (exigidas && defectos == 0) prueba::fallar(__FILE__, __LINE__, "ninguna escena trae objetos Def_");
    if (casos > 0)
        std::cout << "  fixtures: " << casos << " escenas, " << defectos << " componentes por defecto\n";
}
