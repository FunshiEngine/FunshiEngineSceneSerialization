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
#include "funshi/escena/Prefab.h"

using namespace funshi::escena;

PRUEBA(prefab_ida_y_vuelta) {
    NodoEscena casa;
    casa.objeto = objetoNuevo(5, "Casa");
    casa.objeto.datos<Transform>()->posicion[0] = 3.f;
    casa.objeto.agregar(Model{"Modelos/casa.obj"});
    casa.objeto.tag = "Edificio";
    NodoEscena puerta;
    puerta.objeto = objetoNuevo(6, "Puerta");
    puerta.objeto.agregar(CubeCollider{});
    casa.hijos.push_back(puerta);

    Resultado<Bytes> b = escribirPrefab(casa);
    VERIFICAR_OK(b);
    if (!b.ok()) return;
    // "PRAB" y version 1.
    VERIFICAR_IGUAL(int((*b)[0]), 0x50);
    VERIFICAR_IGUAL(int((*b)[4]), 1);

    Resultado<NodoEscena> leido = leerPrefab(*b);
    VERIFICAR_OK(leido);
    if (!leido.ok()) return;
    VERIFICAR_IGUAL(leido->objeto.id, 0);  // el motor descarta los ids
    VERIFICAR_IGUAL(leido->objeto.nombre(), std::string("Casa"));
    VERIFICAR_IGUAL(leido->objeto.tag, std::string("Edificio"));
    VERIFICAR_IGUAL(leido->objeto.componentes.size(), 2u);
    VERIFICAR_IGUAL(leido->objeto.datos<Transform>()->posicion[0], 3.f);
    VERIFICAR_IGUAL(leido->hijos.size(), 1u);
    VERIFICAR(leido->hijos[0].objeto.datos<CubeCollider>() != nullptr);
}

PRUEBA(prefab_sin_transform_trae_uno) {
    Escritor out;
    out.u32(0x42415250u);
    out.u32(1);
    out.booleano(true);
    out.i32(9);
    out.i32(1);
    char nombre[25] = "Luz";
    out.crudo(nombre, 25);
    out.u32(0x31474154u);
    out.u32(1);
    out.cadena32("Untagged");
    out.u32(1);
    out.cadena32("Light");
    escribirDatos(out, Light{});
    out.u32(0);
    Resultado<NodoEscena> r = leerPrefab(out.tomar());
    VERIFICAR_OK(r);
    if (!r.ok()) return;
    VERIFICAR(r->objeto.datos<Transform>() != nullptr);
    VERIFICAR(r->objeto.datos<Light>() != nullptr);
}

PRUEBA(prefab_rechaza_opacos_y_rotos) {
    NodoEscena n;
    n.objeto = objetoNuevo(1, "Cielo");
    n.objeto.cantidadOpacos = 1;
    n.objeto.primerTipoOpaco = "Skybox";
    Resultado<Bytes> b = escribirPrefab(n);
    VERIFICAR(!b.ok());
    if (!b.ok()) VERIFICAR(b.error().find("Skybox") != std::string::npos);

    NodoEscena roto;
    roto.errorCarga = "x";
    VERIFICAR(!escribirPrefab(roto).ok());

    VERIFICAR(!leerPrefab(Bytes{1, 2, 3}).ok());
}

PRUEBA(prefab_rutas_de_assets_relativas) {
    NodoEscena nodo;
    nodo.objeto = objetoNuevo(0, "Arbol");
    Model modelo;
    modelo.ruta = "/p/srcDemo/arbol.obj";
    nodo.objeto.agregar(modelo);
    Resultado<Bytes> bytes = escribirPrefab(nodo, "/p/srcDemo");
    VERIFICAR_OK(bytes);
    if (!bytes.ok()) return;
    const std::string crudo(bytes->begin(), bytes->end());
    VERIFICAR(crudo.find("/p/srcDemo") == std::string::npos);
    Resultado<NodoEscena> leido = leerPrefab(*bytes, "/p/srcDemo");
    VERIFICAR_OK(leido);
    if (leido.ok()) VERIFICAR_IGUAL(leido->objeto.datos<Model>()->ruta, std::string("/p/srcDemo/arbol.obj"));
}

PRUEBA(prefab_v2_y_v3_nombres_largos) {
    NodoEscena raiz;
    raiz.objeto = objetoNuevo(0, "panel_configuracion_audio_principal_v3");
    NodoEscena hijo;
    hijo.objeto = objetoNuevo(1, "btn_opc_musica_partida_acento");
    hijo.objeto.agregar(Color{{0.1f, 0.2f, 0.3f}});
    raiz.hijos.push_back(hijo);

    Resultado<Bytes> b3 = escribirPrefab(raiz);
    VERIFICAR_OK(b3);
    if (!b3.ok()) return;
    Resultado<NodoEscena> leido = leerPrefab(*b3);
    VERIFICAR_OK(leido);
    if (!leido.ok()) return;
    VERIFICAR_IGUAL(leido->objeto.nombre(), std::string("panel_configuracion_audio_principal_v3"));
    VERIFICAR_IGUAL(leido->hijos.size(), 1u);
    VERIFICAR_IGUAL(leido->hijos[0].objeto.nombre(), std::string("btn_opc_musica_partida_acento"));
}
