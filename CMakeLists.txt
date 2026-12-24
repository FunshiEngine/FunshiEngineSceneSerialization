# FunshiEngineSceneSerialization - Formato de escena de FunshiEngine
# Copyright 2026 Gianfranco Ivan Enrique
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.16)

project(FunshiEngineSceneSerialization VERSION 0.0.06 LANGUAGES CXX)

# Por defecto se compilan las pruebas solo cuando este es el proyecto
# principal; dentro de otro proyecto (el motor, el MCP) no.
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(_funshi_escena_principal ON)
else()
    set(_funshi_escena_principal OFF)
endif()
# Como proyecto principal se compila en C++17 exacto. Va antes de crear los
# targets: CMAKE_CXX_STANDARD solo se aplica a los que se crean despues, y un
# compilador que use C++20 por defecto cambia el tipo de path::u8string().
if(_funshi_escena_principal)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()
option(FUNSHI_ESCENA_TESTS "Compilar las pruebas" ${_funshi_escena_principal})
option(FUNSHI_ESCENA_ASAN "Compilar con AddressSanitizer y UBSan (GCC/Clang)" OFF)
set(FUNSHI_ESCENA_NLOHMANN_INCLUDE "" CACHE PATH
    "Carpeta que contiene nlohmann/json.hpp. Vacia: usar el target nlohmann_json::nlohmann_json o descargarlo")

add_library(funshi_escena
    src/BanderaEditor.cpp
    src/Bytes.cpp
    src/Componentes.cpp
    src/Escena.cpp
    src/Escenas.cpp
    src/Indice.cpp
    src/Json.cpp
    src/Manifiesto.cpp
    src/Objeto.cpp
    src/Prefab.cpp
)
add_library(funshi::escena ALIAS funshi_escena)

target_compile_features(funshi_escena PUBLIC cxx_std_17)
target_include_directories(funshi_escena PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)

# nlohmann/json (el motor y el MCP usan la 3.11.3).
if(FUNSHI_ESCENA_NLOHMANN_INCLUDE)
    target_include_directories(funshi_escena PUBLIC ${FUNSHI_ESCENA_NLOHMANN_INCLUDE})
elseif(TARGET nlohmann_json::nlohmann_json)
    target_link_libraries(funshi_escena PUBLIC nlohmann_json::nlohmann_json)
else()
    include(FetchContent)
    FetchContent_Declare(funshi_escena_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d)
    FetchContent_MakeAvailable(funshi_escena_json)
    target_link_libraries(funshi_escena PUBLIC nlohmann_json::nlohmann_json)
endif()

if(MSVC)
    target_compile_options(funshi_escena PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(funshi_escena PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(FUNSHI_ESCENA_ASAN AND NOT MSVC)
    target_compile_options(funshi_escena PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(funshi_escena PUBLIC -fsanitize=address,undefined)
endif()

if(FUNSHI_ESCENA_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
