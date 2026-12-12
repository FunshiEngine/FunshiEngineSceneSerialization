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

add_executable(generar-escenas "${CMAKE_CURRENT_LIST_DIR}/GenerarEscenas.cpp")
target_include_directories(generar-escenas PRIVATE
    ${SRC_DIR}
    ${CMAKE_SOURCE_DIR}/External
    ${CMAKE_SOURCE_DIR}/External/imgui)
target_link_libraries(generar-escenas PRIVATE funshi_engine)
set_target_properties(generar-escenas PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
