cmake_minimum_required(VERSION 3.22)

# 配布用：Apple Silicon（arm64）専用。ONNX Runtime の dylib が arm64 のため。
# project() より前に書く。dylib が universal なら、この2行は変えてよい
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")

project(Analog VERSION 1.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ビルド後に ~/Library/Audio/Plug-Ins/VST3 へ自動でコピーするか
option(ANALOGY_INSTALL_VST3 "Copy the VST3 to ~/Library/Audio/Plug-Ins/VST3 after build" ON)

# ---------------------------------------------------------------------------
# ONNX Runtime（リポジトリ直下の lib/onnxruntime に展開しておく。README 参照）
# ---------------------------------------------------------------------------
set(ONNXRUNTIME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib/onnxruntime")

if (NOT EXISTS "${ONNXRUNTIME_DIR}/lib/libonnxruntime.dylib")
    message(FATAL_ERROR "ONNX Runtime not found: ${ONNXRUNTIME_DIR}/lib/libonnxruntime.dylib\n"
            "Download the osx-arm64 package and extract it to lib/onnxruntime (see README).")
endif()

# libonnxruntime.dylib はシンボリックリンクなので、バージョン付きの実体のパスを得る
file(REAL_PATH "${ONNXRUNTIME_DIR}/lib/libonnxruntime.dylib" ORT_DYLIB_REAL)
get_filename_component(ORT_DYLIB_NAME "${ORT_DYLIB_REAL}" NAME)

# バイナリが探す名前（install name。例: @rpath/libonnxruntime.1.dylib）で同梱する。
# 実体のファイル名と install name が違うことがあり、違うと起動時に dylib が見つからない
execute_process(COMMAND otool -D "${ORT_DYLIB_REAL}"
        OUTPUT_VARIABLE ORT_OTOOL_OUT
        OUTPUT_STRIP_TRAILING_WHITESPACE)
string(REGEX REPLACE "^.*\n" "" ORT_INSTALL_NAME "${ORT_OTOOL_OUT}")
get_filename_component(ORT_BUNDLE_NAME "${ORT_INSTALL_NAME}" NAME)
if (ORT_BUNDLE_NAME STREQUAL "")
    set(ORT_BUNDLE_NAME "${ORT_DYLIB_NAME}")
endif()
if (NOT ORT_INSTALL_NAME MATCHES "^@rpath/")
    message(WARNING "ONNX Runtime install name is not @rpath-based: ${ORT_INSTALL_NAME}")
endif()
message(STATUS "ONNX Runtime install name: ${ORT_INSTALL_NAME}")

# JUCE（git submodule）
add_subdirectory(JUCE)

# ---------------------------------------------------------------------------
# プラグイン本体
# ---------------------------------------------------------------------------
juce_add_plugin(Analogy
        COMPANY_NAME "kit-sh"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        # JUCE のコピーは、Models や dylib を入れる前に走るので使わない。
        # 代わりに、下で自前のコピーを最後に行う
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE Anlg
        PLUGIN_CODE Anlg
        FORMATS VST3 Standalone
        PRODUCT_NAME "Analogy"
)

target_sources(Analogy PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/SynthVoice.cpp
        Source/SynthVoice.h
        Source/OscPanel.cpp
        Source/OscPanel.h
        Source/Constants.h
        Source/LFO.h
        Source/Panels.h
        Source/SynthLookAndFeel.h
        Source/UiParts.h
        Source/PresetBar.h
        Source/PresetManager.h
)

target_link_libraries(Analogy
        PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# VST2 版は存在しないので、VST3 を VST2 の置き換えとして扱わない
# （これが無いと、JUCE が「VST2/VST3 でパラメーターIDが衝突するかも」と #error で止める）
target_compile_definitions(Analogy PUBLIC JUCE_VST3_CAN_REPLACE_VST2=0)

# ONNX Runtime
target_include_directories(Analogy PRIVATE ${ONNXRUNTIME_DIR}/include)
target_link_libraries(Analogy PRIVATE ${ORT_DYLIB_REAL})

# 開発中（Debug）だけ、ソース側の Models を直接見る
if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(Analogy PRIVATE MODELS_DIR_DEV="${CMAKE_CURRENT_SOURCE_DIR}/Models")
endif()

# ---------------------------------------------------------------------------
# アプリ／プラグインの中に Models と ONNX Runtime を同梱する
# ---------------------------------------------------------------------------
foreach(fmt Standalone VST3)
    set(tgt Analogy_${fmt})

    # ビルドフォルダの絶対パスではなく、バンドル内の Frameworks を見に行く
    set_target_properties(${tgt} PROPERTIES
            BUILD_WITH_INSTALL_RPATH TRUE
            INSTALL_RPATH "@loader_path/../Frameworks")

    add_custom_command(TARGET ${tgt} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/Models"
            "$<TARGET_BUNDLE_CONTENT_DIR:${tgt}>/Resources/Models"
            COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_BUNDLE_CONTENT_DIR:${tgt}>/Frameworks"
            COMMAND ${CMAKE_COMMAND} -E copy
            "${ORT_DYLIB_REAL}"
            "$<TARGET_BUNDLE_CONTENT_DIR:${tgt}>/Frameworks/${ORT_BUNDLE_NAME}"
            # Apple Silicon では署名が必要。仮署名（ad-hoc）を付ける
            COMMAND codesign --force --deep -s - "$<TARGET_BUNDLE_DIR:${tgt}>"
            VERBATIM)
endforeach()

# 同梱が終わったあとで、VST3 を ~/Library にインストールする（開発中の確認用）
if (APPLE AND ANALOGY_INSTALL_VST3)
    add_custom_command(TARGET Analogy_VST3 POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory
            "$ENV{HOME}/Library/Audio/Plug-Ins/VST3"
            # 古いコピー（前回の dylib など）が残らないよう、先に消す
            COMMAND ${CMAKE_COMMAND} -E remove_directory
            "$ENV{HOME}/Library/Audio/Plug-Ins/VST3/Analogy.vst3"
            COMMAND ${CMAKE_COMMAND} -E copy_directory
            "$<TARGET_BUNDLE_DIR:Analogy_VST3>"
            "$ENV{HOME}/Library/Audio/Plug-Ins/VST3/Analogy.vst3"
            VERBATIM)
endif()