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

#include "Ayuda.h"
#include "Prueba.h"
#include "funshi/escena/BanderaEditor.h"
#include "funshi/escena/Escena.h"

using namespace funshi::escena;
namespace fs = std::filesystem;

namespace {

std::string leerTexto(const std::string& ruta) {
    Bytes b;
    leerArchivo(ruta, b);
    return std::string(b.begin(), b.end());
}

Escena escenaDePrueba() {
    Escena e = Escena::nueva();
    Resultado<NodoEscena*> camara = e.crear("Camara");
    camara.valor()->objeto.agregar(CameraComponent{});
    Resultado<NodoEscena*> casa = e.crear("Casa");
    const std::int32_t idCasa = casa.valor()->objeto.id;
    casa.valor()->objeto.agregar(Model{"Modelos/casa.obj"});
    Resultado<NodoEscena*> puerta = e.crear("Puerta", idCasa);
    puerta.valor()->objeto.datos<Transform>()->posicion[2] = 1.f;
    return e;
}

}  // namespace

PRUEBA(escena_guardar_y_cargar) {
    ayuda::CarpetaTemporal dir;
    const RutasEscena rutas = RutasEscena::desdeMemoria(dir.str());
    Escena e = escenaDePrueba();
    VERIFICAR_OK(e.guardar(rutas));

    // El indice se escribe en modo texto, como el motor: en Windows cada
    // linea termina en \r\n.
#ifdef _WIN32
    const std::string fin = "\r\n";
#else
    const std::string fin = "\n";
#endif
    std::string esperado;
    for (const char* linea : {"ObjectN0.db", "=>", "ObjectN1.db", "ObjectN2.db", "=>", "ObjectN3.db", "<=", "<="})
        esperado += std::string(linea) + fin;
    VERIFICAR_IGUAL(leerTexto(rutas.indice()), esperado);
    VERIFICAR(fs::exists(rutas.objeto(3)));
    VERIFICAR(fs::exists(rutas.manifiesto()));

    Resultado<Escena> cargada = Escena::cargar(rutas);
    VERIFICAR_OK(cargada);
    if (!cargada.ok()) return;
    VERIFICAR(cargada->avisos().empty());
    VERIFICAR(cargada->ids() == (std::vector<std::int32_t>{0, 1, 2, 3}));
    const NodoEscena* puerta = cargada->buscar(3);
    VERIFICAR(puerta && puerta->cargado());
    if (!puerta) return;
    VERIFICAR_IGUAL(puerta->objeto.nombre(), std::string("Puerta"));
    // El TransformOrigin es el Transform del padre; la raiz no tiene.
    VERIFICAR(puerta->objeto.transformOrigen.has_value());
    VERIFICAR(!cargada->raiz()->objeto.transformOrigen.has_value());
    VERIFICAR_IGUAL(cargada->buscar(2)->objeto.datos<Model>()->ruta, std::string("Modelos/casa.obj"));
}

PRUEBA(escena_indice_inexistente_es_vacia) {
    ayuda::CarpetaTemporal dir;
    Resultado<Escena> e = Escena::cargar(RutasEscena::desdeMemoria(dir.str()));
    VERIFICAR_OK(e);
    if (e.ok()) VERIFICAR(e->vacia());
}

PRUEBA(escena_huerfanos_se_borran) {
    ayuda::CarpetaTemporal dir;
    const RutasEscena rutas = RutasEscena::desdeMemoria(dir.str());
    Escena e = escenaDePrueba();
    VERIFICAR_OK(e.guardar(rutas));
    // Archivos que no son de la escena: uno huerfano y otros que no se tocan.
    escribirArchivoAtomico(rutas.objeto(42), Bytes{1});
    escribirArchivoAtomico(rutas.directorioObjetos() + "/ObjectN42.db.bak", Bytes{1});
    escribirArchivoAtomico(rutas.directorioObjetos() + "/notas.txt", Bytes{1});
    VERIFICAR(e.quitar(2).ok());  // Casa y Puerta
    VERIFICAR_OK(e.guardar(rutas));
    VERIFICAR(!fs::exists(rutas.objeto(42)));
    VERIFICAR(!fs::exists(rutas.objeto(2)));
    VERIFICAR(!fs::exists(rutas.objeto(3)));
    VERIFICAR(fs::exists(rutas.objeto(0)));
    VERIFICAR(fs::exists(rutas.directorioObjetos() + "/ObjectN42.db.bak"));
    VERIFICAR(fs::exists(rutas.directorioObjetos() + "/notas.txt"));
}

PRUEBA(escena_objeto_roto_se_conserva) {
    ayuda::CarpetaTemporal dir;
    const RutasEscena rutas = RutasEscena::desdeMemoria(dir.str());
    Escena e = escenaDePrueba();
    VERIFICAR_OK(e.guardar(rutas));
    const Bytes roto = {1, 2, 3, 4, 5};
    escribirArchivoAtomico(rutas.objeto(1), roto);
    fs::remove(rutas.objeto(3));

    Resultado<Escena> cargada = Escena::cargar(rutas);
    VERIFICAR_OK(cargada);
    if (!cargada.ok()) return;
    VERIFICAR_IGUAL(cargada->avisos().size(), 2u);
    VERIFICAR(!cargada->buscar(1)->cargado());
    VERIFICAR(!cargada->buscar(3)->archivoExistia);
    VERIFICAR_OK(cargada->guardar(rutas));
    Bytes leido;
    leerArchivo(rutas.objeto(1), leido);
    VERIFICAR(leido == roto);
    VERIFICAR(!fs::exists(rutas.objeto(3)));
    // Sigue en el indice.
    VERIFICAR(leerTexto(rutas.indice()).find("ObjectN3.db") != std::string::npos);
}

PRUEBA(escena_mover_y_quitar) {
    Escena e = escenaDePrueba();
    VERIFICAR(!e.mover(2, 3).ok());  // dentro de su propio hijo
    VERIFICAR(!e.mover(0, 1).ok());  // la raiz
    VERIFICAR_OK(e.mover(3, 1));
    VERIFICAR_IGUAL(e.padreDe(3)->objeto.id, 1);
    VERIFICAR(!e.quitar(0).ok());
    Resultado<NodoEscena> q = e.quitar(1);
    VERIFICAR_OK(q);
    if (q.ok()) VERIFICAR_IGUAL(q->hijos.size(), 1u);
    VERIFICAR(e.buscar(3) == nullptr);
    VERIFICAR_IGUAL(e.siguienteId(), 3);
}

PRUEBA(escena_insertar_reasigna_ids) {
    Escena e = escenaDePrueba();
    NodoEscena nodo;
    nodo.objeto = objetoNuevo(2, "Copia");  // id en uso
    NodoEscena hijo;
    hijo.objeto = objetoNuevo(0, "Hijo");
    nodo.hijos.push_back(hijo);
    Resultado<NodoEscena*> r = e.insertar(nodo);
    VERIFICAR_OK(r);
    if (!r.ok()) return;
    VERIFICAR_IGUAL(r.valor()->objeto.id, 4);
    VERIFICAR_IGUAL(r.valor()->hijos[0].objeto.id, 5);
}

PRUEBA(escena_manifiesto_con_raiz_de_assets) {
    ayuda::CarpetaTemporal dir;
    const std::string raiz = (dir.ruta() / "srcDemo").u8string();
    OpcionesEscena opciones;
    opciones.raizAssets = raiz;
    const RutasEscena rutas = RutasEscena::desdeMemoria(dir.str());

    Escena e = Escena::nueva(opciones);
    Resultado<NodoEscena*> casa = e.crear("Casa");
    casa.valor()->objeto.agregar(Model{raiz + "/Modelos/casa.obj"});
    VERIFICAR_OK(e.guardar(rutas));
    // El manifiesto guarda la ruta relativa, el .db la absoluta.
    VERIFICAR(leerTexto(rutas.manifiesto()).find("\"Modelos/casa.obj\"") != std::string::npos);

    // Si el manifiesto cambia, gana sobre el .db.
    std::string json = leerTexto(rutas.manifiesto());
    json.replace(json.find("casa.obj"), 8, "otra.obj");
    escribirArchivoAtomico(rutas.manifiesto(), json);
    Resultado<Escena> cargada = Escena::cargar(rutas, opciones);
    VERIFICAR_OK(cargada);
    if (cargada.ok())
        VERIFICAR_IGUAL(cargada->buscar(1)->objeto.datos<Model>()->ruta, raiz + "/Modelos/otra.obj");
}

PRUEBA(escena_manifiesto_conserva_lo_opaco) {
    ayuda::CarpetaTemporal dir;
    const RutasEscena rutas = RutasEscena::desdeMemoria(dir.str());
    Escena e = Escena::nueva();
    VERIFICAR_OK(e.guardar(rutas));
    // Un objeto con Skybox (opaco para la biblioteca) y sus caras.
    Objeto cielo = objetoNuevo(1, "Cielo");
    Escritor skybox;
    skybox.cadena64("Skybox");
    skybox.u8(0);
    cielo.cantidadOpacos = 1;
    cielo.bytesOpacos = skybox.tomar();
    cielo.primerTipoOpaco = "Skybox";
    escribirArchivoAtomico(rutas.objeto(1), escribirObjeto(cielo));
    escribirArchivoAtomico(rutas.indice(), std::string("ObjectN0.db\n=>\nObjectN1.db\n<=\n"));
    escribirArchivoAtomico(rutas.manifiesto(),
                           std::string(R"({"version":2,"assets":{"1":{"caraMasX":"px.png"}}})"));

    Resultado<Escena> cargada = Escena::cargar(rutas);
    VERIFICAR_OK(cargada);
    if (!cargada.ok()) return;
    VERIFICAR_OK(cargada->guardar(rutas));
    VERIFICAR(leerTexto(rutas.manifiesto()).find("px.png") != std::string::npos);
}

PRUEBA(escena_bandera_editor) {
    ayuda::CarpetaTemporal dir;
    VERIFICAR(!estadoEditor(dir.str()).cambiosSinGuardar);
    const fs::path bandera = dir.ruta() / ".editor_dirty";
    {
        std::ofstream(bandera) << "pid=0\n";
    }
    VERIFICAR(estadoEditor(dir.str()).cambiosSinGuardar);
    {
        // Un pid que no existe: bandera huerfana, se borra.
        std::ofstream(bandera) << "pid=2147483000\n";
    }
    VERIFICAR(!estadoEditor(dir.str()).cambiosSinGuardar);
    VERIFICAR(!fs::exists(bandera));
}

// Como el motor v0.6.3: las rutas de assets van relativas en el .db y vuelven
// absolutas al cargar con la misma raiz.
PRUEBA(escena_rutas_de_assets_relativas_en_el_db) {
    ayuda::CarpetaTemporal dir;
    const RutasEscena rutas = RutasEscena::desdeMemoria(dir.str());
    OpcionesEscena opciones;
    opciones.raizAssets = "/proyecto/srcDemo";
    Escena e = Escena::nueva(opciones);
    Resultado<NodoEscena*> casa = e.crear("Casa");
    VERIFICAR_OK(casa);
    if (!casa.ok()) return;
    Model modelo;
    modelo.ruta = "/proyecto/srcDemo/Modelos/casa.obj";
    (*casa)->objeto.agregar(modelo);
    Material material;
    material.mapaNormal = "/proyecto/srcDemo/Texturas/n.png";
    material.mapaDifuso = "/otra/parte/d.png";  // fuera de la raiz: queda igual
    (*casa)->objeto.agregar(material);
    AudioSource audio;
    audio.clip = "/proyecto/srcDemo/Sonidos/a.wav";
    (*casa)->objeto.agregar(audio);
    const std::int32_t id = (*casa)->objeto.id;
    VERIFICAR_OK(e.guardar(rutas));

    const std::string db = leerTexto(rutas.objeto(id));
    VERIFICAR(db.find("Modelos/casa.obj") != std::string::npos);
    VERIFICAR(db.find("/proyecto/srcDemo") == std::string::npos);
    VERIFICAR(db.find("/otra/parte/d.png") != std::string::npos);
    // En memoria no cambio nada.
    VERIFICAR_IGUAL((*casa)->objeto.datos<Model>()->ruta, std::string("/proyecto/srcDemo/Modelos/casa.obj"));

    Resultado<Escena> cargada = Escena::cargar(rutas, opciones);
    VERIFICAR_OK(cargada);
    if (!cargada.ok()) return;
    const NodoEscena* nodo = cargada->buscar(id);
    VERIFICAR(nodo != nullptr);
    if (!nodo) return;
    VERIFICAR_IGUAL(nodo->objeto.datos<Model>()->ruta, std::string("/proyecto/srcDemo/Modelos/casa.obj"));
    VERIFICAR_IGUAL(nodo->objeto.datos<Material>()->mapaNormal, std::string("/proyecto/srcDemo/Texturas/n.png"));
    VERIFICAR_IGUAL(nodo->objeto.datos<Material>()->mapaDifuso, std::string("/otra/parte/d.png"));
    VERIFICAR_IGUAL(nodo->objeto.datos<AudioSource>()->clip, std::string("/proyecto/srcDemo/Sonidos/a.wav"));

    // Sin cambios, guardar de nuevo deja los mismos bytes.
    VERIFICAR_OK(cargada->guardar(rutas));
    VERIFICAR_IGUAL(leerTexto(rutas.objeto(id)), db);
}
