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

# Se pasa al configurar el motor con -DCMAKE_PROJECT_INCLUDE=<este archivo>.
# Agrega el generador de escenas al build del motor una vez que el target
# funshi_engine existe (al final de su CMakeLists.txt).
get_property(_funshi_generador_listo GLOBAL PROPERTY FUNSHI_GENERADOR_ESCENAS)
if(NOT _funshi_generador_listo)
    set_property(GLOBAL PROPERTY FUNSHI_GENERADOR_ESCENAS TRUE)
    # Los argumentos de un DEFER se evaluan al ejecutarse la llamada, cuando
    # CMAKE_CURRENT_LIST_DIR ya es la carpeta del motor: la ruta se fija ahora.
    cmake_language(EVAL CODE
        "cmake_language(DEFER DIRECTORY [[${CMAKE_SOURCE_DIR}]] CALL include [[${CMAKE_CURRENT_LIST_DIR}/AgregarGenerador.cmake]])")
endif()
