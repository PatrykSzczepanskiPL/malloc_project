#
# DANTE :: System Automatycznych Testów Jednostkowych oraz Akceptacyjnych
# Tomasz Jaworski, 2018-2020
#
# Plik wygenerowany automatycznie
# Znacznik czasowy: 2025-12-16 18:21:10.563670
#

cmake_minimum_required(VERSION 3.17)
project(project1 C)

# Przyjmij standard C11
set(CMAKE_C_STANDARD 11)

# Ustaw opcje kompilatora (z raportu Dante)
add_compile_options(
      "-Werror"
      "-fdiagnostics-color"
      "-ggdb3"
      "-xc"
      "-fmax-errors=5"
      "-std=c11"
      "-Wno-error=implicit-fallthrough"
      "-Wno-parentheses"
      "-D_ANSI_OUTPUT"
      "-Wno-error=unused-parameter"
      "-Wno-error=parentheses"
      "-Wall"
      "-pedantic"
      "-Wextra"
      "-D_GNU_SOURCE"
      "-DINSIDE_DANTE"
      "-Werror=vla"

)

# Ustaw opcje konsolidatora (z raportu Dante)
add_link_options(
        "-Wl,-wrap,main"
        "-ggdb3"
        "-Wl,-cref"
        "-Wl,-Map=main.map"
)

# Utwórz target 'project1' i dodaj do niego pliki źródlowe:
add_executable(project1
        "heap.c"
        "main.c"
        "unit_helper_v2.c"
        "unit_test_v2.c"
        "rdebug.c"
        "memmanager.c"
)

# Dołącz niezbędne biblioteki
target_link_libraries(project1
        "m"
        "pthread"
)