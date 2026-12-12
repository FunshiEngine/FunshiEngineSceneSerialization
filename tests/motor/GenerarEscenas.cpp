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
// Genera escenas con el motor real (FunshiEngineOpenGL) para las pruebas de
// la biblioteca. Se compila dentro del build del motor (ver Inyectar.cmake) y
// solo corre en el CI: necesita las dependencias de sistema del motor.
//
// Uso: generar-escenas <carpeta de salida>
// Deja en la salida una carpeta por caso con:
//   Memory/Binarios/SceneBBDDObjetos.txt, Scene/ObjectN*.db y SceneSceneAssets.json
//   raiz_assets.txt: la raiz de assets con que se guardo el manifiesto

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

#include "Assets/Mallas/AssetManager.h"
#include "Behaviour/Reflection/BehaviourReflection.h"
#include "Configuracion/EditorConfig.h"
#include "Events/EventBus.h"
#include "Objetos/Componentes/Audio/AudioSource.h"
#include "Objetos/Componentes/Colliders/CubeCollider.h"
#include "Objetos/Componentes/Colliders/EsfereCollider.h"
#include "Objetos/Componentes/Escena/CameraComponent.h"
#include "Objetos/Componentes/Escena/Grid.h"
#include "Objetos/Componentes/Escena/Light.h"
#include "Objetos/Componentes/Escena/Transform.h"
#include "Objetos/Componentes/Render/Color.h"
#include "Objetos/Componentes/Render/Material.h"
#include "Objetos/Componentes/Render/Model.h"
#include "Objetos/Componentes/Render/SpriteRenderer.h"
#include "Objetos/Componentes/RigidBody/RigidBody.h"
#include "Objetos/Componentes/Scripting/Script.h"
#include "Objetos/GameObject.h"
#include "Objetos/GameObjectFactory.h"
#include "Scenes/Editor/EditorController.h"
#include "Scenes/Registro/SceneRegistry.h"
#include "Scenes/Serializacion/ManifiestoAssets.h"
#include "Scenes/Serializacion/SceneSerializer.h"

namespace fs = std::filesystem;

namespace {

struct Mundo {
    SceneRegistry registro;
    EventBus eventos;
    AssetManager assets;
    EditorController editor{&registro, nullptr, &eventos, &assets};
    SceneSerializer serializador{&registro, &editor, &assets};

    GameObject* crear(const char* nombre, GameObject* padre = nullptr) {
        if (!padre) padre = registro.getRoot();
        auto objeto = GameObjectFactory::createSimpleObject(padre);
        std::snprintf(objeto->inputName, sizeof(objeto->inputName), "%s", nombre);
        return editor.createGameObject(std::move(objeto), padre);
    }

    void agregar(GameObject* o, Component* c) { editor.addComponent(o, std::unique_ptr<Component>(c)); }

    void guardar(const fs::path& caso, const std::string& raizAssets) {
        const fs::path binarios = caso / "Memory" / "Binarios";
        fs::create_directories(binarios / "Scene");
        const std::string prefijo = (binarios / "Scene").string();
        serializador.save(prefijo);
        registro.refreshGameObjectView();
        ManifiestoAssets::guardar(prefijo + "SceneAssets.json", registro.getGameObjects());
        std::ofstream(caso / "raiz_assets.txt") << raizAssets;
    }
};

ReflejoScripts::ValorCampo campo(const char* nombre, ReflejoScripts::TagTipo tag) {
    ReflejoScripts::ValorCampo v;
    v.nombre = nombre;
    v.tag = tag;
    return v;
}

// Todos los componentes soportados, con valores que no son los de fabrica.
void casoComponentes(const fs::path& salida) {
    const fs::path caso = salida / "componentes";
    const std::string raiz = (caso / "srcDemo").string();
    EditorConfig::fijarRaizAssets(raiz);
    Mundo m;

    GameObject* casa = m.crear("Casa");
    casa->setTag("Edificio");
    casa->getComponent<Transform>()->setTranslatef(1.5f, 0.f, -3.f);
    casa->getComponent<Transform>()->setRotatef(45.f, 0.f, 1.f, 0.f);
    casa->getComponent<Transform>()->setScalef(2.f, 2.f, 2.f);
    // Un .obj minimo de verdad: Model::setPath carga la malla al momento.
    fs::create_directories(fs::path(raiz) / "Modelos");
    std::ofstream(fs::path(raiz) / "Modelos" / "casa.obj")
        << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    auto* modelo = new Model();
    modelo->setPath(raiz + "/Modelos/casa.obj");
    m.agregar(casa, modelo);
    auto* material = new Material();
    material->setAmbient(0.1f, 0.2f, 0.3f);
    material->setShininess(64.f);
    material->setDiffuseMapPath(raiz + "/Texturas/ladrillo.png");
    material->setNormalMapPath(raiz + "/Texturas/ladrillo_n.png");
    material->setUvScale(4.f, 2.f);
    material->setUvOffset(0.25f, 0.f);
    m.agregar(casa, material);
    auto* color = new Color();
    color->setColor(0.9f, 0.1f, 0.4f);
    m.agregar(casa, color);

    GameObject* puerta = m.crear("Puerta", casa);
    puerta->getComponent<Transform>()->setTranslatef(0.f, 0.f, 1.f);
    auto* cubo = new CubeCollider(1.f, 2.f, 0.5f, puerta->getComponent<Transform>(), puerta);
    cubo->setVisibleEnEscena(true);
    m.agregar(puerta, cubo);
    auto* cuerpo = new RigidBody(cubo, 3.f);
    m.agregar(puerta, cuerpo);
    auto* script = new Script();
    script->setDllPath(raiz + "/Scripts/Puerta.cpp");
    script->setNombreComponente("Puerta");
    auto vida = campo("vida", ReflejoScripts::TagTipo::Entero);
    vida.contenido = 100;
    auto velocidad = campo("velocidad", ReflejoScripts::TagTipo::Flotante);
    velocidad.contenido = 3.5f;
    auto destino = campo("destino", ReflejoScripts::TagTipo::Vec3);
    destino.contenido = vec3(1.f, 2.f, 3.f);
    auto nombres = campo("nombres", ReflejoScripts::TagTipo::Textos);
    nombres.contenido = std::vector<std::string>{"a", "bb"};
    auto danio = campo("danio", ReflejoScripts::TagTipo::Doble);
    danio.contenido = 2.25;
    auto arma = campo("arma", ReflejoScripts::TagTipo::Grupo);
    arma.contenido = std::vector<ReflejoScripts::ValorCampo>{danio};
    script->obtenerValores() = {vida, velocidad, destino, nombres, arma};
    m.agregar(puerta, script);

    GameObject* camara = m.crear("Camara");
    auto* cam = new CameraComponent();
    cam->setFov(60.f);
    cam->setProjection(CameraComponent::Projection::Orthographic);
    cam->setOrthoSize(8.f);
    cam->setPintar(true);
    m.agregar(camara, cam);
    auto* audio = new AudioSource();
    audio->setRutaClip(raiz + "/Sonidos/viento.wav");
    audio->setVolume(0.5f);
    audio->setLoop(true);
    audio->setEspacial(true);
    m.agregar(camara, audio);

    GameObject* sol = m.crear("Sol");
    auto* luz = new Light();
    luz->setType(LightType::SPOT);
    luz->setDiffuse(1.f, 0.9f, 0.8f);
    luz->setAttenuation(1.f, 0.05f, 0.01f);
    luz->setSpotCutOff(30.f);
    m.agregar(sol, luz);

    GameObject* heroe = m.crear("Heroe");
    auto* sprite = new SpriteRenderer();
    sprite->setRutaTextura(raiz + "/Sprites/heroe.png");
    sprite->setTint(1.f, 0.5f, 0.5f, 1.f);
    sprite->setTamano(2.f, 3.f);
    sprite->setFiltroCercano(true);
    m.agregar(heroe, sprite);
    auto* esfera = new EsfereCollider(0.75f, heroe->getComponent<Transform>(), heroe);
    m.agregar(heroe, esfera);

    // Un componente que la biblioteca no conoce, entre dos que si.
    GameObject* suelo = m.crear("Suelo");
    auto* grid = new Grid();
    grid->setTam(50.f);
    m.agregar(suelo, grid);
    m.agregar(suelo, new Light());

    m.guardar(caso, raiz);
}

// Un objeto por tipo con el componente recien construido, para comparar los
// valores por defecto de la biblioteca con los del motor.
void casoPorDefecto(const fs::path& salida) {
    const fs::path caso = salida / "por_defecto";
    const std::string raiz = (caso / "srcDemo").string();
    EditorConfig::fijarRaizAssets(raiz);
    Mundo m;
    m.crear("Def_Transform");
    m.agregar(m.crear("Def_Color"), new Color());
    m.agregar(m.crear("Def_Model"), new Model());
    m.agregar(m.crear("Def_Material"), new Material());
    m.agregar(m.crear("Def_SpriteRenderer"), new SpriteRenderer());
    m.agregar(m.crear("Def_CameraComponent"), new CameraComponent());
    m.agregar(m.crear("Def_Light"), new Light());
    m.agregar(m.crear("Def_AudioSource"), new AudioSource());
    m.agregar(m.crear("Def_Script"), new Script());
    GameObject* cubo = m.crear("Def_CubeCollider");
    m.agregar(cubo, new CubeCollider(5.f, cubo->getComponent<Transform>(), cubo));
    GameObject* esfera = m.crear("Def_EsfereCollider");
    m.agregar(esfera, new EsfereCollider(5.f, esfera->getComponent<Transform>(), esfera));
    GameObject* cuerpo = m.crear("Def_RigidBody");
    auto* colCuerpo = new EsfereCollider(5.f, cuerpo->getComponent<Transform>(), cuerpo);
    m.agregar(cuerpo, colCuerpo);
    m.agregar(cuerpo, new RigidBody(colCuerpo, 1.f));
    m.guardar(caso, raiz);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "uso: generar-escenas <carpeta de salida>\n";
        return 2;
    }
    const fs::path salida = fs::absolute(argv[1]);
    fs::create_directories(salida);
    casoComponentes(salida);
    casoPorDefecto(salida);
    std::cout << "escenas generadas en " << salida.string() << "\n";
    return 0;
}
