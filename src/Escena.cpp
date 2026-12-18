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
#include "funshi/escena/Escena.h"

#include <algorithm>
#include <filesystem>
#include <functional>
#include <set>
#include <system_error>
#include <unordered_set>

#include "funshi/escena/Indice.h"

namespace funshi::escena {

namespace fs = std::filesystem;

namespace {

template <class Nodo, class F>
void recorrer(Nodo& nodo, F&& f) {
    f(nodo);
    for (auto& hijo : nodo.hijos) recorrer(hijo, f);
}

template <class Nodo>
Nodo* buscarEn(Nodo& nodo, std::int32_t id) {
    if (nodo.objeto.id == id) return &nodo;
    for (auto& hijo : nodo.hijos)
        if (Nodo* n = buscarEn(hijo, id)) return n;
    return nullptr;
}

NodoEscena* padreEn(NodoEscena& nodo, std::int32_t id) {
    for (NodoEscena& hijo : nodo.hijos) {
        if (hijo.objeto.id == id) return &nodo;
        if (NodoEscena* p = padreEn(hijo, id)) return p;
    }
    return nullptr;
}

NodoEscena cargarNodo(const Nodo& entrada, const RutasEscena& rutas,
                      std::vector<std::string>& avisos) {
    NodoEscena nodo;
    nodo.objeto.id = entrada.id;
    const std::string ruta = rutas.objeto(entrada.id);
    std::string error;
    if (!leerArchivo(ruta, nodo.bytesOriginales, &error)) {
        nodo.archivoExistia = false;
        nodo.errorCarga = error.empty() ? "no se pudo leer " + ruta : error;
    } else {
        Resultado<Objeto> leido = leerObjeto(nodo.bytesOriginales);
        if (leido.ok()) {
            nodo.objeto = std::move(leido).valor();
            // El motor toma el id del indice, no el del .db.
            nodo.objeto.id = entrada.id;
            nodo.bytesOriginales.clear();
        } else {
            nodo.errorCarga = "ObjectN" + std::to_string(entrada.id) + ".db: " + leido.error();
        }
    }
    if (!nodo.errorCarga.empty()) avisos.push_back(nodo.errorCarga);
    for (const Nodo& hijo : entrada.hijos) nodo.hijos.push_back(cargarNodo(hijo, rutas, avisos));
    return nodo;
}

void escribirIndiceNodo(const NodoEscena& nodo, Nodo& destino) {
    destino.id = nodo.objeto.id;
    for (const NodoEscena& hijo : nodo.hijos) {
        destino.hijos.emplace_back();
        escribirIndiceNodo(hijo, destino.hijos.back());
    }
}

// ObjectN<digitos>.db -> id. Mismo criterio que la limpieza de huerfanos del
// motor, pero exigiendo que el nombre termine en .db.
bool idDeArchivo(const std::string& nombre, std::int32_t& id) {
    if (nombre.rfind("ObjectN", 0) != 0) return false;
    if (nombre.size() < 11 || nombre.compare(nombre.size() - 3, 3, ".db") != 0) return false;
    const std::string digitos = nombre.substr(7, nombre.size() - 10);
    if (digitos.empty() || digitos.size() > 9) return false;
    for (char c : digitos)
        if (c < '0' || c > '9') return false;
    id = static_cast<std::int32_t>(std::stol(digitos));
    return true;
}

}  // namespace

RutasEscena RutasEscena::desdeMemoria(const std::string& carpetaMemory) {
    RutasEscena r;
    r.prefijo = carpetaMemory + "/Binarios/Scene";
    return r;
}

RutasEscena RutasEscena::desdePrefijo(const std::string& carpetaMemory,
                                      const std::string& prefijoRelativo) {
    RutasEscena r;
    r.prefijo = carpetaMemory + "/" + prefijoRelativo;
    return r;
}

std::string RutasEscena::objeto(std::int32_t id) const {
    return prefijo + "/ObjectN" + std::to_string(id) + ".db";
}

Escena Escena::nueva(const OpcionesEscena& opciones) {
    Escena e;
    e.opciones_ = opciones;
    NodoEscena raiz;
    raiz.objeto = objetoNuevo(0, "Scene");
    e.raiz_ = std::move(raiz);
    return e;
}

Resultado<Escena> Escena::cargar(const RutasEscena& rutas, const OpcionesEscena& opciones) {
    Escena e;
    e.opciones_ = opciones;

    std::error_code ec;
    if (!fs::exists(fs::u8path(rutas.indice()), ec)) return e;

    Bytes crudo;
    std::string error;
    if (!leerArchivo(rutas.indice(), crudo, &error))
        return Resultado<Escena>::fallo(error.empty() ? "no se pudo leer " + rutas.indice() : error);
    const Indice indice = leerIndice(std::string(crudo.begin(), crudo.end()));
    e.versionFormato_ = indice.version;
    for (const std::string& aviso : indice.avisos)
        e.avisos_.push_back("linea ignorada del indice: '" + aviso + "'");
    if (indice.raices.empty()) return e;
    if (indice.raices.size() > 1)
        e.avisos_.push_back("el indice tiene " + std::to_string(indice.raices.size()) +
                            " raices; el motor se queda con la ultima");

    e.raiz_ = cargarNodo(indice.raices.back(), rutas, e.avisos_);
    // Como el deserialize de cada componente: rutas del .db contra la raiz.
    recorrer(*e.raiz_, [&e, &opciones](NodoEscena& nodo) {
        if (!nodo.cargado()) return;
        if (nodo.objeto.formato == FormatoObjeto::FOB2 && e.versionFormato_ < 2) {
            e.versionFormato_ = 2;
        }
        absolutizarRutasDeAssets(nodo.objeto, opciones.raizAssets);
    });

    // Manifiesto: tolerante como el motor; si falla se usan las rutas del .db.
    Bytes json;
    if (fs::exists(fs::u8path(rutas.manifiesto()), ec) && leerArchivo(rutas.manifiesto(), json)) {
        Resultado<Manifiesto> manifiesto = leerManifiesto(std::string(json.begin(), json.end()));
        if (!manifiesto.ok()) {
            e.avisos_.push_back("manifiesto ignorado: " + manifiesto.error());
        } else {
            e.manifiesto_ = std::move(manifiesto).valor();
            for (auto& [id, entrada] : e.manifiesto_) absolutizarEntrada(entrada, opciones.raizAssets);
            recorrer(*e.raiz_, [&e](NodoEscena& nodo) {
                if (!nodo.cargado()) return;
                auto it = e.manifiesto_.find(nodo.objeto.id);
                if (it != e.manifiesto_.end()) aplicarManifiesto(it->second, nodo.objeto);
            });
        }
    }
    return e;
}

Estado Escena::guardar(const RutasEscena& rutas) {
    std::error_code ec;
    const fs::path directorio = fs::u8path(rutas.directorioObjetos());
    fs::create_directories(directorio, ec);
    if (ec) return Estado::fallo("no se pudo crear " + rutas.directorioObjetos() + ": " + ec.message());

    // Como savePreOrder: un hijo con id 0 pisaria ObjectN0.db (la raiz).
    if (raiz_) {
        for (NodoEscena& hijo : raiz_->hijos)
            recorrer(hijo, [this](NodoEscena& nodo) {
                if (nodo.objeto.id == 0) nodo.objeto.id = siguienteId();
            });
    }

    // 1. Los .db de cada objeto, con el TransformOrigin del padre.
    bool usarFob2 = versionFormato_ >= 2;
    if (raiz_ && !usarFob2) {
        recorrer(*raiz_, [&usarFob2](const NodoEscena& nodo) {
            if (!nodo.cargado()) return;
            if (nodo.objeto.formato == FormatoObjeto::FOB2 ||
                nodo.objeto.nombre().size() > kLargoNombre - 1 ||
                !nodo.objeto.opacosFob2.empty()) {
                usarFob2 = true;
            }
        });
    }
    const int versionEscritura = usarFob2 ? 2 : 1;
    std::unordered_set<std::int32_t> ids;
    std::function<Estado(NodoEscena&, const Transform*)> escribir =
        [&](NodoEscena& nodo, const Transform* transformPadre) -> Estado {
        ids.insert(nodo.objeto.id);
        std::string error;
        if (nodo.cargado()) {
            Objeto copia = nodo.objeto;
            if (usarFob2) copia.formato = FormatoObjeto::FOB2;
            if (transformPadre)
                copia.transformOrigen = *transformPadre;
            else
                copia.transformOrigen.reset();
            relativizarRutasDeAssets(copia, opciones_.raizAssets);
            if (!escribirArchivoAtomico(rutas.objeto(nodo.objeto.id), escribirObjeto(copia), &error))
                return Estado::fallo(error);
        } else if (nodo.archivoExistia) {
            // Sin tocar: se reescriben los mismos bytes por si el id cambio.
            if (!escribirArchivoAtomico(rutas.objeto(nodo.objeto.id), nodo.bytesOriginales, &error))
                return Estado::fallo(error);
        }
        const Transform* propio = nodo.cargado() ? nodo.objeto.datos<Transform>() : nullptr;
        for (NodoEscena& hijo : nodo.hijos) {
            Estado estado = escribir(hijo, propio);
            if (!estado.ok()) return estado;
        }
        return Estado::correcto();
    };
    if (raiz_) {
        Estado estado = escribir(*raiz_, nullptr);
        if (!estado.ok()) return estado;
    }

    // 2. Indice.
    std::vector<Nodo> raices;
    if (raiz_) {
        raices.emplace_back();
        escribirIndiceNodo(*raiz_, raices.back());
    }
    std::string error;
    if (!escribirArchivoAtomico(rutas.indice(), escribirIndice(raices, versionEscritura), &error))
        return Estado::fallo(error);

    // 3. Manifiesto: las rutas de lo que la biblioteca conoce salen de los
    // componentes; el resto se conserva de la entrada anterior.
    Manifiesto nuevo;
    if (raiz_) {
        recorrer(*raiz_, [this, &nuevo](const NodoEscena& nodo) {
            EntradaManifiesto entrada;
            auto it = manifiesto_.find(nodo.objeto.id);
            if (it != manifiesto_.end()) entrada = it->second;
            if (nodo.cargado()) {
                recogerManifiesto(nodo.objeto, entrada);
                if (!nodo.objeto.tieneOpacos()) {
                    // Sin componentes opacos no puede haber Skybox, interfaz,
                    // particulas ni animacion.
                    EntradaManifiesto limpia;
                    limpia.malla = entrada.malla;
                    limpia.texturas = entrada.texturas;
                    limpia.scripts = entrada.scripts;
                    entrada = std::move(limpia);
                }
            }
            if (!entrada.vacia()) nuevo[nodo.objeto.id] = std::move(entrada);
        });
    }
    manifiesto_ = nuevo;
    for (auto& [id, entrada] : nuevo) relativizarEntrada(entrada, opciones_.raizAssets);
    if (!escribirArchivoAtomico(rutas.manifiesto(), escribirManifiesto(nuevo), &error))
        return Estado::fallo(error);

    // 4. Binarios huerfanos (nunca ObjectN0.db). Se borran al final para que un
    // fallo a mitad de camino no deje el indice apuntando a archivos borrados.
    for (const auto& entrada : fs::directory_iterator(directorio, ec)) {
        std::error_code ec2;
        if (!entrada.is_regular_file(ec2)) continue;
        std::int32_t id = 0;
        if (!idDeArchivo(entrada.path().filename().u8string(), id)) continue;
        if (id == 0 || ids.count(id)) continue;
        fs::remove(entrada.path(), ec2);
    }

    // Lo escrito ya es el estado en disco.
    if (raiz_)
        recorrer(*raiz_, [](NodoEscena& nodo) {
            if (!nodo.cargado()) return;
            nodo.bytesOriginales.clear();
        });
    return Estado::correcto();
}

NodoEscena* Escena::buscar(std::int32_t id) { return raiz_ ? buscarEn(*raiz_, id) : nullptr; }

const NodoEscena* Escena::buscar(std::int32_t id) const {
    return raiz_ ? buscarEn(*raiz_, id) : nullptr;
}

NodoEscena* Escena::padreDe(std::int32_t id) { return raiz_ ? padreEn(*raiz_, id) : nullptr; }

std::int32_t Escena::siguienteId() const {
    std::int32_t siguiente = 1;
    if (raiz_)
        recorrer(*raiz_, [&siguiente](const NodoEscena& nodo) {
            siguiente = std::max(siguiente, nodo.objeto.id + 1);
        });
    return siguiente;
}

std::vector<std::int32_t> Escena::ids() const {
    std::vector<std::int32_t> salida;
    if (raiz_) recorrer(*raiz_, [&salida](const NodoEscena& nodo) { salida.push_back(nodo.objeto.id); });
    return salida;
}

Resultado<NodoEscena*> Escena::crear(const std::string& nombre, std::optional<std::int32_t> padre) {
    NodoEscena nodo;
    nodo.objeto = objetoNuevo(0, nombre);
    return insertar(std::move(nodo), padre);
}

Resultado<NodoEscena*> Escena::insertar(NodoEscena nodo, std::optional<std::int32_t> padre) {
    if (!raiz_) return Resultado<NodoEscena*>::fallo("la escena no tiene raiz");
    NodoEscena* destino = padre ? buscar(*padre) : &*raiz_;
    if (!destino) return Resultado<NodoEscena*>::fallo("no existe el objeto padre " + std::to_string(*padre));

    std::set<std::int32_t> usados;
    for (std::int32_t id : ids()) usados.insert(id);
    std::int32_t siguiente = siguienteId();
    recorrer(nodo, [&](NodoEscena& n) {
        if (n.objeto.id == 0 || usados.count(n.objeto.id)) {
            while (usados.count(siguiente)) ++siguiente;
            n.objeto.id = siguiente;
        }
        usados.insert(n.objeto.id);
    });
    destino->hijos.push_back(std::move(nodo));
    return &destino->hijos.back();
}

Estado Escena::mover(std::int32_t id, std::int32_t nuevoPadre) {
    if (!raiz_) return Estado::fallo("la escena esta vacia");
    if (raiz_->objeto.id == id) return Estado::fallo("no se puede mover la raiz");
    NodoEscena* nodo = buscar(id);
    if (!nodo) return Estado::fallo("no existe el objeto " + std::to_string(id));
    if (buscarEn(*nodo, nuevoPadre))
        return Estado::fallo("no se puede mover un objeto dentro de si mismo o de un hijo suyo");
    if (!buscar(nuevoPadre)) return Estado::fallo("no existe el objeto padre " + std::to_string(nuevoPadre));
    Resultado<NodoEscena> quitado = quitar(id);
    if (!quitado.ok()) return Estado::fallo(quitado.error());
    buscar(nuevoPadre)->hijos.push_back(std::move(quitado).valor());
    return Estado::correcto();
}

Resultado<NodoEscena> Escena::quitar(std::int32_t id) {
    if (!raiz_) return Resultado<NodoEscena>::fallo("la escena esta vacia");
    if (raiz_->objeto.id == id) return Resultado<NodoEscena>::fallo("no se puede quitar la raiz");
    NodoEscena* padre = padreDe(id);
    if (!padre) return Resultado<NodoEscena>::fallo("no existe el objeto " + std::to_string(id));
    auto it = std::find_if(padre->hijos.begin(), padre->hijos.end(),
                           [id](const NodoEscena& n) { return n.objeto.id == id; });
    NodoEscena quitado = std::move(*it);
    padre->hijos.erase(it);
    return quitado;
}

}  // namespace funshi::escena
