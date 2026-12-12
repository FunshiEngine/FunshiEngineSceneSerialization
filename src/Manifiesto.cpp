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
#include "funshi/escena/Manifiesto.h"

#include <algorithm>
#include <cctype>
#include <exception>

#include <nlohmann/json.hpp>

#include "funshi/escena/Objeto.h"

namespace funshi::escena {

namespace {

constexpr int kVersionManifiesto = 2;

constexpr std::array<const char*, 6> kCaras = {"caraMasX",   "caraMenosX", "caraMasY",
                                               "caraMenosY", "caraMasZ",   "caraMenosZ"};

std::array<std::string*, 6> caras(EntradaManifiesto& e) {
    return {&e.caraMasX, &e.caraMenosX, &e.caraMasY, &e.caraMenosY, &e.caraMasZ, &e.caraMenosZ};
}

std::array<const std::string*, 6> caras(const EntradaManifiesto& e) {
    return {&e.caraMasX, &e.caraMenosX, &e.caraMasY, &e.caraMenosY, &e.caraMasZ, &e.caraMenosZ};
}

nlohmann::json entradaAJson(const EntradaManifiesto& e) {
    nlohmann::json objeto = nlohmann::json::object();
    if (!e.malla.empty()) objeto["malla"] = e.malla;
    nlohmann::json texturas = nlohmann::json::array();
    for (const std::string& t : e.texturas) texturas.push_back(t);
    objeto["texturas"] = std::move(texturas);
    if (!e.scripts.empty()) {
        nlohmann::json scripts = nlohmann::json::array();
        for (const std::string& s : e.scripts)
            if (!s.empty()) scripts.push_back(s);
        if (!scripts.empty()) objeto["scripts"] = std::move(scripts);
    }
    const auto c = caras(e);
    for (std::size_t i = 0; i < c.size(); ++i)
        if (!c[i]->empty()) objeto[kCaras[i]] = *c[i];
    if (!e.interfazHtml.empty()) objeto["interfazHtml"] = e.interfazHtml;
    if (std::any_of(e.uiTexturas.begin(), e.uiTexturas.end(),
                    [](const std::string& t) { return !t.empty(); })) {
        nlohmann::json ui = nlohmann::json::array();
        for (const std::string& t : e.uiTexturas) ui.push_back(t);
        objeto["uiTexturas"] = std::move(ui);
    }
    if (!e.particulasPerfil.empty()) objeto["particulasPerfil"] = e.particulasPerfil;
    if (!e.particulasTextura.empty()) objeto["particulasTextura"] = e.particulasTextura;
    if (!e.animacionClip.empty()) objeto["animacionClip"] = e.animacionClip;
    return objeto;
}

bool jsonAEntrada(const nlohmann::json& objeto, EntradaManifiesto& e) {
    if (!objeto.is_object()) return false;
    auto texto = [&objeto](const char* clave, std::string& destino) {
        auto it = objeto.find(clave);
        if (it != objeto.end() && it->is_string()) destino = it->get<std::string>();
    };
    texto("malla", e.malla);
    if (auto it = objeto.find("scripts"); it != objeto.end() && it->is_array()) {
        for (const auto& s : *it)
            if (s.is_string() && !s.get<std::string>().empty())
                e.scripts.push_back(s.get<std::string>());
    } else if (auto it2 = objeto.find("script"); it2 != objeto.end() && it2->is_string()) {
        if (!it2->get<std::string>().empty()) e.scripts.push_back(it2->get<std::string>());
    }
    if (auto it = objeto.find("texturas"); it != objeto.end() && it->is_array()) {
        const std::size_t n = std::min<std::size_t>(it->size(), e.texturas.size());
        for (std::size_t i = 0; i < n; ++i)
            if ((*it)[i].is_string()) e.texturas[i] = (*it)[i].get<std::string>();
    }
    const auto c = caras(e);
    for (std::size_t i = 0; i < c.size(); ++i) texto(kCaras[i], *c[i]);
    texto("interfazHtml", e.interfazHtml);
    if (auto it = objeto.find("uiTexturas"); it != objeto.end() && it->is_array()) {
        for (const auto& t : *it)
            e.uiTexturas.push_back(t.is_string() ? t.get<std::string>() : std::string());
    }
    texto("particulasPerfil", e.particulasPerfil);
    texto("particulasTextura", e.particulasTextura);
    texto("animacionClip", e.animacionClip);
    return true;
}

// Precedencia del manifiesto (ManifiestoAssetsCore::resolverRuta).
int aplicarRuta(const std::string& persistida, std::string& vigente) {
    if (persistida.empty() || persistida == vigente) return 0;
    vigente = persistida;
    return 1;
}

bool esSeparador(char c) {
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

bool bytesEquivalentes(char a, char b) {
    if (a == b) return true;
#ifdef _WIN32
    if (std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)))
        return true;
#endif
    return esSeparador(a) && esSeparador(b);
}

// Igual que rutaBajo de PathUtils del motor.
bool rutaBajo(const std::string& ruta, const std::string& prefijo) {
    if (ruta.size() < prefijo.size()) return false;
    for (std::size_t i = 0; i < prefijo.size(); ++i)
        if (!bytesEquivalentes(ruta[i], prefijo[i])) return false;
    if (ruta.size() == prefijo.size()) return true;
    return esSeparador(ruta[prefijo.size()]);
}

bool esRutaAbsoluta(const std::string& ruta) {
    if (ruta.empty()) return false;
    if (ruta[0] == '/' || ruta[0] == '\\') return true;
    return ruta.size() >= 2 && std::isalpha(static_cast<unsigned char>(ruta[0])) && ruta[1] == ':';
}

template <typename F>
void paraCadaRuta(EntradaManifiesto& e, F&& f) {
    f(e.malla);
    for (std::string& t : e.texturas) f(t);
    for (std::string& s : e.scripts) f(s);
    for (std::string* cara : caras(e)) f(*cara);
    f(e.interfazHtml);
    for (std::string& t : e.uiTexturas) f(t);
    f(e.particulasPerfil);
    f(e.particulasTextura);
    f(e.animacionClip);
}

}  // namespace

std::string absolutizarRuta(const std::string& ruta, const std::string& raiz) {
    if (raiz.empty() || ruta.empty() || esRutaAbsoluta(ruta)) return ruta;
    return raiz + "/" + ruta;
}

std::string relativizarRuta(const std::string& ruta, const std::string& raiz) {
    if (raiz.empty() || !rutaBajo(ruta, raiz)) return ruta;
    if (ruta.size() == raiz.size()) return std::string();
    return ruta.substr(raiz.size() + 1);
}

void absolutizarEntrada(EntradaManifiesto& entrada, const std::string& raiz) {
    paraCadaRuta(entrada, [&raiz](std::string& r) { r = absolutizarRuta(r, raiz); });
}

void relativizarEntrada(EntradaManifiesto& entrada, const std::string& raiz) {
    paraCadaRuta(entrada, [&raiz](std::string& r) { r = relativizarRuta(r, raiz); });
}

bool EntradaManifiesto::vacia() const {
    if (!malla.empty() || !interfazHtml.empty() || !particulasPerfil.empty() ||
        !particulasTextura.empty() || !animacionClip.empty())
        return false;
    for (const std::string& t : texturas)
        if (!t.empty()) return false;
    for (const std::string& s : scripts)
        if (!s.empty()) return false;
    for (const std::string* cara : caras(*this))
        if (!cara->empty()) return false;
    for (const std::string& t : uiTexturas)
        if (!t.empty()) return false;
    return true;
}

Resultado<Manifiesto> leerManifiesto(const std::string& texto) {
    try {
        const nlohmann::json documento = nlohmann::json::parse(texto);
        if (!documento.is_object() || !documento.contains("assets"))
            return Resultado<Manifiesto>::fallo("el manifiesto no tiene \"assets\"");
        Manifiesto manifiesto;
        for (const auto& [clave, valor] : documento["assets"].items()) {
            std::int32_t id = 0;
            try {
                id = static_cast<std::int32_t>(std::stoi(clave));
            } catch (const std::exception&) {
                continue;
            }
            EntradaManifiesto entrada;
            if (jsonAEntrada(valor, entrada)) manifiesto[id] = std::move(entrada);
        }
        return manifiesto;
    } catch (const std::exception& e) {
        return Resultado<Manifiesto>::fallo(std::string("manifiesto invalido: ") + e.what());
    }
}

std::string escribirManifiesto(const Manifiesto& manifiesto) {
    nlohmann::json documento;
    documento["version"] = kVersionManifiesto;
    nlohmann::json assets = nlohmann::json::object();
    for (const auto& [id, entrada] : manifiesto) assets[std::to_string(id)] = entradaAJson(entrada);
    documento["assets"] = std::move(assets);
    return documento.dump(2) + "\n";
}

int aplicarManifiesto(const EntradaManifiesto& entrada, Objeto& objeto) {
    int cambios = 0;
    std::size_t indiceScript = 0;
    for (Componente& c : objeto.componentes) {
        if (auto* model = std::get_if<Model>(&c.datos)) {
            cambios += aplicarRuta(entrada.malla, model->ruta);
        } else if (auto* m = std::get_if<Material>(&c.datos)) {
            cambios += aplicarRuta(entrada.texturas[0], m->mapaDifuso);
            cambios += aplicarRuta(entrada.texturas[1], m->mapaEspecular);
            cambios += aplicarRuta(entrada.texturas[2], m->mapaNormal);
            cambios += aplicarRuta(entrada.texturas[3], m->mapaEmision);
        } else if (auto* s = std::get_if<Script>(&c.datos)) {
            // Mismo recorrido que el motor: el i-esimo script toma la i-esima
            // ruta y vuelve a empezar si hay mas scripts que rutas.
            if (entrada.scripts.empty()) continue;
            if (indiceScript < entrada.scripts.size()) {
                cambios += aplicarRuta(entrada.scripts[indiceScript], s->ruta);
                ++indiceScript;
            } else {
                indiceScript = 0;
            }
            if (indiceScript >= entrada.scripts.size()) indiceScript = 0;
        }
    }
    return cambios;
}

void recogerManifiesto(const Objeto& objeto, EntradaManifiesto& entrada) {
    entrada.malla.clear();
    entrada.texturas.fill(std::string());
    entrada.scripts.clear();
    // El motor toma la malla del primer Model.
    if (const Model* model = objeto.datos<Model>()) entrada.malla = model->ruta;
    for (const Componente& c : objeto.componentes) {
        if (const auto* m = std::get_if<Material>(&c.datos)) {
            entrada.texturas = {m->mapaDifuso, m->mapaEspecular, m->mapaNormal, m->mapaEmision};
        } else if (const auto* s = std::get_if<Script>(&c.datos)) {
            entrada.scripts.push_back(s->ruta);
        }
    }
}

}  // namespace funshi::escena
