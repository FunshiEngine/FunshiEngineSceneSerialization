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
#include "funshi/escena/Json.h"

using namespace funshi::escena;
using nlohmann::json;

PRUEBA(json_componente_claves_del_cli) {
    Componente c;
    c.nombreTipo = "CameraComponent";
    CameraComponent cam;
    cam.cerca = 0.1f;
    cam.proyeccion = CameraComponent::Ortografica;
    c.datos = cam;
    const json j = componenteAJson(c);
    VERIFICAR_IGUAL(j["type"].get<std::string>(), std::string("CameraComponent"));
    VERIFICAR_IGUAL(j["projection"].get<std::string>(), std::string("orthographic"));
    // Sin ruido de float: 0.1 y no 0.10000000149011612.
    VERIFICAR_IGUAL(j["near"].dump(), std::string("0.1"));
    VERIFICAR(j.contains("orthoSize"));
}

PRUEBA(json_cambio_parcial) {
    DatosComponente d = Transform{};
    VERIFICAR_OK(aplicarJson(json{{"position", {1, 2, 3}}}, d));
    const Transform& t = std::get<Transform>(d);
    VERIFICAR_IGUAL(t.posicion[2], 3.f);
    VERIFICAR_IGUAL(t.escala[0], 1.f);

    // Clave desconocida o forma mala: error y sin cambios.
    VERIFICAR(!aplicarJson(json{{"position", {9, 9, 9}}, {"colour", 1}}, d).ok());
    VERIFICAR(!aplicarJson(json{{"position", {9, 9}}}, d).ok());
    VERIFICAR_IGUAL(std::get<Transform>(d).posicion[0], 1.f);
}

PRUEBA(json_alias_del_cli) {
    DatosComponente r = RigidBody{};
    VERIFICAR_OK(aplicarJson(json{{"masa", 4}}, r));
    VERIFICAR_IGUAL(std::get<RigidBody>(r).masa, 4.f);
    DatosComponente l = Light{};
    VERIFICAR_OK(aplicarJson(json{{"lightType", "spot"}, {"attenuation", {1, 0.5, 0.25}}}, l));
    VERIFICAR_IGUAL(std::get<Light>(l).tipo, std::int32_t(Light::Foco));
    VERIFICAR_IGUAL(std::get<Light>(l).cuadratica, 0.25f);
}

PRUEBA(json_collider_anidado) {
    Resultado<DatosComponente> d =
        componenteDesdeJson(json{{"type", "CubeCollider"},
                                 {"halfExtents", {1, 2, 3}},
                                 {"offset", {{"position", {0, 1, 0}}}}});
    VERIFICAR_OK(d);
    if (!d.ok()) return;
    const CubeCollider& c = std::get<CubeCollider>(*d);
    VERIFICAR_IGUAL(c.semiEjes[1], 2.f);
    VERIFICAR_IGUAL(c.base.desplazamiento.posicion[1], 1.f);
    VERIFICAR(!componenteDesdeJson(json{{"type", "CubeCollider"}, {"offset", {{"x", 1}}}}).ok());
    VERIFICAR(!componenteDesdeJson(json{{"type", "Skybox"}}).ok());
}

PRUEBA(json_script_campos) {
    const json entrada = {
        {"type", "Script"},
        {"scriptPath", "Scripts/Nave.cpp"},
        {"className", "Nave"},
        {"fields",
         {{{"name", "vida"}, {"type", "Entero"}, {"value", 3}},
          {{"name", "arma"},
           {"type", "Grupo"},
           {"value", {{{"name", "danio"}, {"type", "Flotante"}, {"value", 1.5}}}}},
          {{"name", "objetivos"}, {"type", "Objetos"}, {"value", {"Enemigo", "Jefe"}}}}}};
    Resultado<DatosComponente> d = componenteDesdeJson(entrada);
    VERIFICAR_OK(d);
    if (!d.ok()) return;
    Componente c;
    c.nombreTipo = "Script";
    c.datos = *d;
    const json salida = componenteAJson(c);
    VERIFICAR_IGUAL(salida["fields"].dump(), entrada["fields"].dump());

    VERIFICAR(!componenteDesdeJson(json{{"type", "Script"},
                                        {"fields", {{{"name", "x"}, {"type", "Entero"}, {"value", "no"}}}}})
                   .ok());
}

PRUEBA(json_canvas) {
    DatosComponente c = Canvas{};
    VERIFICAR_OK(aplicarJson(json{{"sortOrder", 4}, {"scaleMode", "constantPixels"},
                                  {"referenceResolution", {1280, 720}}},
                             c));
    VERIFICAR_IGUAL(std::get<Canvas>(c).orden, 4);
    VERIFICAR_IGUAL(std::get<Canvas>(c).modoEscalado, std::uint8_t(0));
    VERIFICAR_IGUAL(std::get<Canvas>(c).referencia[1], 720.f);
    VERIFICAR(!aplicarJson(json{{"sortOrder", 1.5}}, c).ok());
    VERIFICAR(!aplicarJson(json{{"scaleMode", "stretch"}}, c).ok());
    VERIFICAR_OK(aplicarJson(json{{"renderMode", "world"}, {"pixelsPerUnit", 50},
                                  {"camera", "Camara HUD"}, {"planeDistance", 3}},
                             c));
    VERIFICAR_IGUAL(std::get<Canvas>(c).modo, std::uint8_t(2));
    VERIFICAR_IGUAL(std::get<Canvas>(c).pixelesPorUnidad, 50.f);
    VERIFICAR_IGUAL(std::get<Canvas>(c).camara, std::string("Camara HUD"));
    VERIFICAR_IGUAL(std::get<Canvas>(c).distancia, 3.f);

    DatosComponente t = TextoUI{};
    VERIFICAR_OK(aplicarJson(json{{"text", "Puntos"}, {"alignment", "left"}}, t));
    VERIFICAR_IGUAL(std::get<TextoUI>(t).texto, std::string("Puntos"));
    VERIFICAR_IGUAL(std::get<TextoUI>(t).alineacion, std::uint8_t(0));

    Componente r;
    r.nombreTipo = "RectTransformUI";
    r.datos = RectTransformUI{};
    const json j = componenteAJson(r);
    VERIFICAR(j.contains("anchorMin"));
    VERIFICAR(j.contains("pivot"));
}

PRUEBA(json_todos_los_tipos_ida_y_vuelta) {
    for (const std::string& tipo : tiposSoportados()) {
        Componente c;
        c.nombreTipo = tipo;
        componentePorDefecto(tipo, c.datos);
        const json j = componenteAJson(c);
        Resultado<DatosComponente> d = componenteDesdeJson(j);
        if (!d.ok()) {
            prueba::fallar(__FILE__, __LINE__, tipo + ": " + d.error());
            continue;
        }
        Componente otro;
        otro.nombreTipo = tipo;
        otro.datos = *d;
        if (componenteAJson(otro) != j) prueba::fallar(__FILE__, __LINE__, "json distinto: " + tipo);
        if (esquemaComponente(tipo).size() + 1 != j.size())
            prueba::fallar(__FILE__, __LINE__, "esquema incompleto: " + tipo);
    }
}

PRUEBA(json_objeto_y_nodo) {
    NodoEscena n;
    n.objeto = objetoNuevo(1, "Caja");
    n.objeto.cantidadOpacos = 2;
    n.objeto.primerTipoOpaco = "Grid";
    NodoEscena roto;
    roto.objeto.id = 2;
    roto.errorCarga = "corrupto";
    n.hijos.push_back(roto);
    const json j = nodoAJson(n);
    VERIFICAR_IGUAL(j["name"].get<std::string>(), std::string("Caja"));
    VERIFICAR_IGUAL(j["unsupportedComponents"]["count"].get<int>(), 2);
    VERIFICAR_IGUAL(j["children"][0]["loadError"].get<std::string>(), std::string("corrupto"));
    VERIFICAR_IGUAL(jerarquiaAJson(n)["children"].size(), 1u);
}
