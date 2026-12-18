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
#include "Prueba.h"
#include "funshi/escena/Indice.h"

using namespace funshi::escena;

PRUEBA(indice_ida_y_vuelta) {
    const std::string texto =
        "ObjectN0.db\n=>\nObjectN1.db\n=>\nObjectN2.db\n<=\nObjectN3.db\n<=\n";
    const Indice i = leerIndice(texto);
    VERIFICAR(i.avisos.empty());
    VERIFICAR_IGUAL(i.raices.size(), 1u);
    VERIFICAR_IGUAL(i.raices[0].hijos.size(), 2u);
    VERIFICAR_IGUAL(i.raices[0].hijos[0].hijos[0].id, 2);
    VERIFICAR_IGUAL(escribirIndice(i.raices), texto);
}

PRUEBA(indice_crlf_y_rutas_viejas) {
    const Indice i = leerIndice("C:\\Proyecto\\Scene\\ObjectN0.db\r\n=>\r\n/x/ObjectN5.db\r\n<=\r\n");
    VERIFICAR_IGUAL(i.raices.size(), 1u);
    VERIFICAR_IGUAL(i.raices[0].hijos.size(), 1u);
    VERIFICAR_IGUAL(i.raices[0].hijos[0].id, 5);
}

PRUEBA(indice_lineas_invalidas_saltean_su_bloque) {
    const Indice i = leerIndice(
        "ObjectN0.db\n=>\nbasura.txt\n=>\nObjectN8.db\n<=\nObjectN0.db\nObjectN4.db\n<=\n");
    VERIFICAR_IGUAL(i.raices.size(), 1u);
    // basura.txt (con su hijo 8) y el hijo con id 0 se ignoran.
    VERIFICAR_IGUAL(i.raices[0].hijos.size(), 1u);
    VERIFICAR_IGUAL(i.raices[0].hijos[0].id, 4);
    VERIFICAR_IGUAL(i.avisos.size(), 2u);
}

PRUEBA(indice_vacio) {
    VERIFICAR(leerIndice("").raices.empty());
    VERIFICAR(leerIndice("\n\n").raices.empty());
    VERIFICAR_IGUAL(escribirIndice({}), std::string());
}

PRUEBA(indice_marcadores_sueltos) {
    // "=>" sin objeto antes y "<=" de mas no rompen la lectura.
    const Indice i = leerIndice("=>\nObjectN0.db\n<=\n<=\n");
    VERIFICAR_IGUAL(i.raices.size(), 1u);
}

PRUEBA(indice_cabecera_version_2) {
    const std::string texto = "# FUNSHI_SCENE_VERSION 2\nObjectN0.db\n=>\nObjectN1.db\n<=\n";
    const Indice i = leerIndice(texto);
    VERIFICAR(i.avisos.empty());
    VERIFICAR_IGUAL(i.version, 2);
    VERIFICAR_IGUAL(i.raices.size(), 1u);
    VERIFICAR_IGUAL(escribirIndice(i.raices, 2), texto);
}
