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

add_executable(funshi_escena_pruebas
    Principal.cpp
    PruebasBytes.cpp
    PruebasComponentes.cpp
    PruebasObjeto.cpp
    PruebasIndice.cpp
    PruebasManifiesto.cpp
    PruebasEscena.cpp
    PruebasEscenas.cpp
    PruebasPrefab.cpp
    PruebasJson.cpp
    PruebasFixtures.cpp
)
target_link_libraries(funshi_escena_pruebas PRIVATE funshi_escena)
target_compile_definitions(funshi_escena_pruebas PRIVATE
    FUNSHI_ESCENA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
if(MSVC)
    target_compile_options(funshi_escena_pruebas PRIVATE /W4 /utf-8)
    # std::getenv es estandar; MSVC lo marca como inseguro (C4996).
    target_compile_definitions(funshi_escena_pruebas PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME funshi_escena_pruebas COMMAND funshi_escena_pruebas)
