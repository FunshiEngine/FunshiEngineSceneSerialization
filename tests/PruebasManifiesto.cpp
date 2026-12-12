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
#include "funshi/escena/Manifiesto.h"
#include "funshi/escena/Objeto.h"

using namespace funshi::escena;

PRUEBA(manifiesto_formato_del_motor) {
    Manifiesto m;
    m[3].malla = "Modelos/casa.obj";
    m[3].scripts = {"Scripts/Puerta.cpp"};
    m[10].caraMasX = "Cielo/px.png";
    const std::string esperado =
        "{\n"
        "  \"assets\": {\n"
        "    \"10\": {\n"
        "      \"caraMasX\": \"Cielo/px.png\",\n"
        "      \"texturas\": [\n"
        "        \"\",\n"
        "        \"\",\n"
        "        \"\",\n"
        "        \"\"\n"
        "      ]\n"
        "    },\n"
        "    \"3\": {\n"
        "      \"malla\": \"Modelos/casa.obj\",\n"
        "      \"scripts\": [\n"
        "        \"Scripts/Puerta.cpp\"\n"
        "      ],\n"
        "      \"texturas\": [\n"
        "        \"\",\n"
        "        \"\",\n"
        "        \"\",\n"
        "        \"\"\n"
        "      ]\n"
        "    }\n"
        "  },\n"
        "  \"version\": 2\n"
        "}\n";
    VERIFICAR_IGUAL(escribirManifiesto(m), esperado);
    Resultado<Manifiesto> leido = leerManifiesto(esperado);
    VERIFICAR_OK(leido);
    if (leido.ok()) VERIFICAR_IGUAL(escribirManifiesto(*leido), esperado);
}

PRUEBA(manifiesto_clave_script_vieja) {
    Resultado<Manifiesto> m =
        leerManifiesto(R"({"assets":{"5":{"script":"Scripts/A.cpp","texturas":["d.png"]}}})");
    VERIFICAR_OK(m);
    if (!m.ok()) return;
    VERIFICAR_IGUAL(m->at(5).scripts.size(), 1u);
    VERIFICAR_IGUAL(m->at(5).texturas[0], std::string("d.png"));
}

PRUEBA(manifiesto_invalido) {
    VERIFICAR(!leerManifiesto("{").ok());
    VERIFICAR(!leerManifiesto("{\"version\":2}").ok());
    // Claves que no son ids se ignoran.
    Resultado<Manifiesto> m = leerManifiesto(R"({"assets":{"x":{},"2":{"malla":"a"}}})");
    VERIFICAR_OK(m);
    if (m.ok()) VERIFICAR_IGUAL(m->size(), 1u);
}

PRUEBA(manifiesto_precedencia) {
    Objeto o = objetoNuevo(1, "A");
    o.agregar(Model{"/viejo/casa.obj"});
    Material mat;
    mat.mapaDifuso = "/viejo/d.png";
    o.agregar(mat);
    Script s1, s2;
    s1.ruta = "/viejo/A.cpp";
    s2.ruta = "/viejo/B.cpp";
    o.agregar(s1);
    o.agregar(s2);

    EntradaManifiesto e;
    e.malla = "/nuevo/casa.obj";
    e.texturas[1] = "/nuevo/s.png";  // la difusa queda: vacia en el manifiesto
    e.scripts = {"/nuevo/A.cpp", "/nuevo/B.cpp"};
    VERIFICAR_IGUAL(aplicarManifiesto(e, o), 4);
    VERIFICAR_IGUAL(o.datos<Model>()->ruta, std::string("/nuevo/casa.obj"));
    VERIFICAR_IGUAL(o.datos<Material>()->mapaDifuso, std::string("/viejo/d.png"));
    VERIFICAR_IGUAL(o.datos<Material>()->mapaEspecular, std::string("/nuevo/s.png"));
    VERIFICAR_IGUAL(std::get<Script>(o.componentes[4].datos).ruta, std::string("/nuevo/B.cpp"));
}

PRUEBA(manifiesto_rutas_relativas) {
    const std::string raiz = "/home/u/FunshiEngine-DATA/Proyectos/Demo/srcDemo";
    VERIFICAR_IGUAL(relativizarRuta(raiz + "/Modelos/a.obj", raiz), std::string("Modelos/a.obj"));
    VERIFICAR_IGUAL(relativizarRuta("/otra/a.obj", raiz), std::string("/otra/a.obj"));
    VERIFICAR_IGUAL(relativizarRuta(raiz + "X/a.obj", raiz), raiz + "X/a.obj");
    VERIFICAR_IGUAL(absolutizarRuta("Modelos/a.obj", raiz), raiz + "/Modelos/a.obj");
    VERIFICAR_IGUAL(absolutizarRuta("C:/a.obj", raiz), std::string("C:/a.obj"));
    VERIFICAR_IGUAL(absolutizarRuta("", raiz), std::string());
    VERIFICAR_IGUAL(absolutizarRuta("a.obj", ""), std::string("a.obj"));
}
