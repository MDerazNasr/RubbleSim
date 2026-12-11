# One test executable for all unit tests. It links only rubblesim_core, so tests
# run without a window or GPU.
add_executable(rubblesim_tests
    test_main.cpp
    test_command_line.cpp
    export/test_export_check.cpp
    export/test_frame_export.cpp
    export/test_metadata.cpp
    export/test_output_layout.cpp
    profiling/test_benchmark.cpp
    profiling/test_benchmark_csv.cpp
    profiling/test_benchmark_summary.cpp
    profiling/test_frame_profile.cpp
    replay/test_determinism.cpp
    replay/test_keyframes.cpp
    replay/test_player.cpp
    replay/test_recording.cpp
    replay/test_scrub.cpp
    replay/test_state_hash.cpp
    replay/test_timeline.cpp
    rendering/test_camera.cpp
    rendering/test_orbit_camera.cpp
    rendering/test_overlays.cpp
    physics/test_mujoco_backend.cpp
    physics/test_mujoco_contacts.cpp
    physics/test_engine_comparison.cpp
    physics/test_shape_behaviour.cpp
    physics/test_mujoco_link.cpp
    physics/test_mujoco_model.cpp
    physics/test_physics_backend.cpp
    physics/test_rotation_state.cpp
    rendering/test_debug_lines.cpp
    rendering/test_debug_overlays.cpp
    rendering/test_occupancy_view.cpp
    rendering/test_pixel_look.cpp
    rendering/test_robot_animator.cpp
    rendering/test_sensor.cpp
    rendering/test_sensor_view.cpp
    rendering/test_robot_model.cpp
    rendering/test_screen_labels.cpp
    rendering/test_trajectory_trails.cpp
    rendering/test_draw_parts.cpp
    rendering/test_batching.cpp
    rendering/test_depth.cpp
    rendering/test_id_mask.cpp
    rendering/test_image.cpp
    rendering/test_primitive_factory.cpp
    sim/test_shape_bounds.cpp
    sim/test_aabb.cpp
    sim/test_occupancy.cpp
    sim/test_path_clearance.cpp
    sim/test_path_timeline.cpp
    sim/test_run_metrics.cpp
    sim/test_settling.cpp
    sim/test_broadphase.cpp
    sim/test_catalogue.cpp
    sim/test_broadphase_compare.cpp
    sim/test_contact.cpp
    sim/test_contact_graph.cpp
    sim/test_contact_heatmap.cpp
    sim/test_contact_records.cpp
    sim/test_fixed_step_clock.cpp
    sim/test_frame_snapshot.cpp
    sim/test_friction.cpp
    sim/test_generator.cpp
    sim/test_input_source.cpp
    sim/test_object.cpp
    sim/test_pause_control.cpp
    sim/test_physics.cpp
    sim/test_position_correction.cpp
    sim/test_phase2_integration.cpp
    sim/test_pusher.cpp
    sim/test_random_objects.cpp
    sim/test_room.cpp
    sim/test_pusher_contacts.cpp
    sim/test_sleep.cpp
    sim/test_spatial_hash.cpp
    sim/test_stability.cpp
    sim/test_support.cpp
    sim/test_random.cpp
    sim/test_scenario.cpp
    sim/test_shapes.cpp
    sim/test_solver.cpp
    sim/test_transform.cpp
    sim/test_world.cpp
)

target_link_libraries(rubblesim_tests
    PRIVATE
        rubblesim_core
        doctest::doctest
        # The link test calls MuJoCo directly to check the library works.
        mujoco::mujoco
        # The export tests read the JSON back (P9.7).
        nlohmann_json::nlohmann_json
)

# Where the tests find the example scenario files.
target_compile_definitions(rubblesim_tests
    PRIVATE
        "RUBBLESIM_CONFIG_DIR=\"${CMAKE_SOURCE_DIR}/configs\""
)

if(NOT MSVC)
    target_compile_options(rubblesim_tests PRIVATE -Wall -Wextra)
endif()

# Register the executable with CTest. ctest runs it and passes if it exits with 0.
add_test(NAME rubblesim_tests COMMAND rubblesim_tests)

# Draws one frame offscreen and checks some pixels. Needs a GPU; skip it with:
# ctest -LE gpu
add_test(NAME rubblesim_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_screenshot.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_BINARY_DIR}/screenshot.ppm")
set_tests_properties(rubblesim_screenshot PROPERTIES LABELS gpu)

# Balls and capsules are drawn round (P4.9).
add_test(NAME rubblesim_shapes_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_shapes.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_SOURCE_DIR}/data/round_shapes.json"
        "${CMAKE_CURRENT_BINARY_DIR}/shapes.ppm")
set_tests_properties(rubblesim_shapes_screenshot PROPERTIES LABELS gpu)

# Contacts are drawn as a cross and a normal arrow, on top (P5.3).
add_test(NAME rubblesim_contacts_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_contacts.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_SOURCE_DIR}/data/contact_stack.json"
        "${CMAKE_CURRENT_BINARY_DIR}/contacts.ppm")
set_tests_properties(rubblesim_contacts_screenshot PROPERTIES LABELS gpu)

# A falling crate's velocity arrow points down, as long as its speed says
# (P5.4).
add_test(NAME rubblesim_velocity_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_velocity.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_SOURCE_DIR}/data/falling_crate.json"
        "${CMAKE_CURRENT_BINARY_DIR}/velocity.ppm")
set_tests_properties(rubblesim_velocity_screenshot PROPERTIES LABELS gpu)

# The broadphase grid's occupied cells are drawn, brighter where objects
# share a cell (P5.5).
add_test(NAME rubblesim_grid_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_grid.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_SOURCE_DIR}/data/grid_cells.json"
        "${CMAKE_CURRENT_BINARY_DIR}/grid.ppm")
set_tests_properties(rubblesim_grid_screenshot PROPERTIES LABELS gpu)

# A falling crate leaves a trail above it, fading with age (P5.8).
add_test(NAME rubblesim_trails_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_trails.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_SOURCE_DIR}/data/falling_trail.json"
        "${CMAKE_CURRENT_BINARY_DIR}/trails.ppm")
set_tests_properties(rubblesim_trails_screenshot PROPERTIES LABELS gpu)

# The same, with the control panel drawn on top.
add_test(NAME rubblesim_panel_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_panel.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_BINARY_DIR}/panel.ppm")
set_tests_properties(rubblesim_panel_screenshot PROPERTIES LABELS gpu)

# The control panel's timing section: graph box, its line and the table.
add_test(NAME rubblesim_timing_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_timing.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_SOURCE_DIR}/data/contact_stack.json"
        "${CMAKE_CURRENT_BINARY_DIR}/timing.ppm")
set_tests_properties(rubblesim_timing_screenshot PROPERTIES LABELS gpu)

# Every example scenario, run twice in one process and in two processes, must
# give the same state hashes (P6.2).
add_test(NAME rubblesim_determinism
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_determinism.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_SOURCE_DIR}/configs")

# Headless runs recorded to files: identical twice, complete, valid (P6.3).
add_test(NAME rubblesim_record
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_record.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_SOURCE_DIR}/configs"
        "${CMAKE_CURRENT_BINARY_DIR}/recordings")

# Recorded runs played back: the same final hash, the same file when
# re-recorded, warnings when the scene changed (P6.4).
add_test(NAME rubblesim_replay
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_replay.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_SOURCE_DIR}/configs"
        "${CMAKE_CURRENT_BINARY_DIR}/replays")
set_tests_properties(rubblesim_replay PROPERTIES LABELS gpu)

# Textured shapes: crisp, upright, the right face's picture; a missing file
# is reported and the object still drawn (P7.2).
add_test(NAME rubblesim_textures_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_textures.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_SOURCE_DIR}/data/textured.json"
        "${CMAKE_CURRENT_BINARY_DIR}/textures.ppm")
set_tests_properties(rubblesim_textures_screenshot PROPERTIES LABELS gpu)

# The art: proportions, no holes, credits, regenerated identically, drawn
# without warnings (P7.3).
add_test(NAME rubblesim_assets
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_assets.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_SOURCE_DIR}"
        "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rubblesim_assets PROPERTIES LABELS gpu)

# The cabin room: tiled planks and boards, the rug, the pictures (P7.6).
add_test(NAME rubblesim_room_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_room.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_SOURCE_DIR}/data/room.json"
        "${CMAKE_CURRENT_BINARY_DIR}/room.ppm")
set_tests_properties(rubblesim_room_screenshot PROPERTIES LABELS gpu)

# The robot model behind the blade: visor, grille, antenna, stripes (P7.7).
add_test(NAME rubblesim_robot_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_robot.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_SOURCE_DIR}/data/robot.json"
        "${CMAKE_CURRENT_BINARY_DIR}/robot.ppm")
set_tests_properties(rubblesim_robot_screenshot PROPERTIES LABELS gpu)

# The pixel look: drawn small and scaled up in crisp blocks (P7.9).
add_test(NAME rubblesim_pixel_screenshot
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_pixel.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_CURRENT_SOURCE_DIR}/data/room.json"
        "${CMAKE_CURRENT_BINARY_DIR}/pixel.ppm")
set_tests_properties(rubblesim_pixel_screenshot PROPERTIES LABELS gpu)

# The floor map on the floor (overlay 9) and in the panel (P7.10).
add_test(NAME rubblesim_occupancy_view
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_occupancy_view.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_SOURCE_DIR}/configs/random_room.json"
        "${CMAKE_CURRENT_BINARY_DIR}/occupancy_view.ppm")
set_tests_properties(rubblesim_occupancy_view PROPERTIES LABELS gpu)

# The blocked doorway's own drive clears its passage, and the headless
# report says so (P7.11).
add_test(NAME rubblesim_doorway_cleared
    COMMAND rubblesim --scenario "${CMAKE_SOURCE_DIR}/configs/blocked_doorway.json"
        --headless --ticks 900)
set_tests_properties(rubblesim_doorway_cleared PROPERTIES
    PASS_REGULAR_EXPRESSION "path       Doorway passage: (9[5-9]|100)\\.[0-9]% free \\(was [0-9.]+%\\), cleared [0-9]+ of [0-9]+ blocked cells \\((9[5-9]|100)\\.[0-9]%\\)")

# The stack collapse settles, and the headless report says when (P7.12).
add_test(NAME rubblesim_stack_settles
    COMMAND rubblesim --scenario "${CMAKE_SOURCE_DIR}/configs/stack_collapse.json"
        --headless --ticks 1200)
set_tests_properties(rubblesim_stack_settles PROPERTIES
    PASS_REGULAR_EXPRESSION "settling   moved at 1\\.[0-9]+ s, settled [2-7]\\.[0-9]+ s later \\(at [0-9.]+ s\\); 18 of 18 objects moved")

# The narrow path's report follows the corridor over time and finds the
# jam (P7.13).
add_test(NAME rubblesim_narrow_path_jams
    COMMAND rubblesim --scenario "${CMAKE_SOURCE_DIR}/configs/narrow_path.json"
        --headless --ticks 1200)
set_tests_properties(rubblesim_narrow_path_jams PROPERTIES
    PASS_REGULAR_EXPRESSION "over time   5\\.0 s: .*flattest   [3-9]\\.[0-9]+ s with no change in the path \\([0-6]\\.[0-9]+ s to")

# Each scripted scenario repeats exactly, headless and drawn (P7.14).
add_test(NAME rubblesim_scripted_runs
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_scripted_runs.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs")
set_tests_properties(rubblesim_scripted_runs PROPERTIES LABELS gpu)

# Jumping in a replay restarts the measurements (P7.12, P7.15).
add_test(NAME rubblesim_replay_measurements
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_replay_measurements.py"
        "$<TARGET_FILE:rubblesim>"
        "${CMAKE_SOURCE_DIR}/configs/stack_collapse.json"
        "${CMAKE_CURRENT_BINARY_DIR}/measurements")

# The benchmark scenarios are the script's output, load cleanly and hold
# exactly 50, 100, 250 and 500 objects (P8.1).
add_test(NAME rubblesim_bench_configs
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_bench_configs.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}")

# The benchmark mode: counts, warm-up, and the real simulation (P8.2).
add_test(NAME rubblesim_benchmark
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_benchmark.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs/bench_100.json")
set_tests_properties(rubblesim_benchmark PROPERTIES LABELS gpu)

# The percentile and summary tests again, built with AddressSanitizer and
# UndefinedBehaviorSanitizer (P8.4): reading one past the end of a vector
# usually "works" by luck, multiplied by 0, so only a sanitizer catches it.
# Only the profiling code, so it builds in seconds (MuJoCo isn't involved).
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    add_executable(rubblesim_summary_sanitized
        test_main.cpp
        profiling/test_benchmark_summary.cpp
        "${CMAKE_SOURCE_DIR}/src/profiling/BenchmarkSummary.cpp"
        "${CMAKE_SOURCE_DIR}/src/profiling/Benchmark.cpp")
    target_include_directories(rubblesim_summary_sanitized
        PRIVATE "${CMAKE_SOURCE_DIR}/include")
    target_link_libraries(rubblesim_summary_sanitized
        PRIVATE doctest::doctest glm::glm)
    target_compile_options(rubblesim_summary_sanitized
        PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer
                -fno-sanitize-recover=all)
    target_link_options(rubblesim_summary_sanitized
        PRIVATE -fsanitize=address,undefined)
    add_test(NAME rubblesim_summary_sanitized
        COMMAND rubblesim_summary_sanitized)
endif()

# The benchmark script, quickly, with this build (P8.5).
add_test(NAME rubblesim_run_benchmark
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_run_benchmark.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}"
        "${CMAKE_CURRENT_BINARY_DIR}/run_benchmark")
set_tests_properties(rubblesim_run_benchmark PROPERTIES LABELS gpu)

# Instanced drawing: as many draw calls for 500 objects as for 50 (P8.6).
add_test(NAME rubblesim_instancing
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_instancing.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs")
set_tests_properties(rubblesim_instancing PROPERTIES LABELS gpu)

# The README's benchmark table is exactly what summary.csv says (P8.7).
add_test(NAME rubblesim_benchmark_table
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/scripts/benchmark_table.py" --check)

# The sensor camera: its own size and view, untouched by the window (P9.1).
add_test(NAME rubblesim_sensor
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_sensor.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_CURRENT_SOURCE_DIR}/data/sensor.json"
        "${CMAKE_CURRENT_BINARY_DIR}/sensor")
set_tests_properties(rubblesim_sensor PROPERTIES LABELS gpu)

# Depth export against geometry worked out by hand (P9.3).
add_test(NAME rubblesim_depth
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_depth.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_CURRENT_SOURCE_DIR}/data/sensor.json"
        "${CMAKE_CURRENT_BINARY_DIR}/depth")
set_tests_properties(rubblesim_depth PROPERTIES LABELS gpu)

# The object-ID mask: exact ids, lined up with the colour image (P9.4).
add_test(NAME rubblesim_ids
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_ids.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs"
        "${CMAKE_CURRENT_SOURCE_DIR}/data" "${CMAKE_CURRENT_BINARY_DIR}/ids")
set_tests_properties(rubblesim_ids PROPERTIES LABELS gpu)

# The floor map as a PNG, from a headless run (P9.5).
add_test(NAME rubblesim_occupancy_export
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_occupancy_export.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs"
        "${CMAKE_CURRENT_BINARY_DIR}/occupancy_export")

# The contact heatmap from a headless run (P9.6).
add_test(NAME rubblesim_heatmap_export
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_heatmap_export.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs"
        "${CMAKE_CURRENT_BINARY_DIR}/heatmap_export")

# Pose and contact JSON of a real run (P9.7).
add_test(NAME rubblesim_frame_json
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_frame_json.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs"
        "${CMAKE_CURRENT_BINARY_DIR}/frame_json")

# metadata.json describes the exports, and its camera matches them (P9.8).
add_test(NAME rubblesim_metadata
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_metadata.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs"
        "${CMAKE_CURRENT_BINARY_DIR}/metadata")
set_tests_properties(rubblesim_metadata PROPERTIES LABELS gpu)

# P9.11: the export checks itself; --check-export names each kind of damage.
add_test(NAME rubblesim_export_checks
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_export_checks.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs"
        "${CMAKE_CURRENT_BINARY_DIR}/export_checks")
set_tests_properties(rubblesim_export_checks PROPERTIES LABELS gpu)

# P9.10: the sensor's live window and frustum.
add_test(NAME rubblesim_sensor_view
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_sensor_view.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs"
        "${CMAKE_CURRENT_BINARY_DIR}/sensor_view")
set_tests_properties(rubblesim_sensor_view PROPERTIES LABELS gpu)

# P9.9: --export-frame writes the scope's output/scenario_NNNN layout.
add_test(NAME rubblesim_output_layout
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_output_layout.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}/configs"
        "${CMAKE_CURRENT_BINARY_DIR}/output_layout")
set_tests_properties(rubblesim_output_layout PROPERTIES LABELS gpu)

# P10.2: the demo scripts, with the debug build (nothing is built).
add_test(NAME rubblesim_demo_scripts
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_demo_scripts.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}"
        "${CMAKE_CURRENT_BINARY_DIR}/demo_scripts")
set_tests_properties(rubblesim_demo_scripts PROPERTIES LABELS gpu)

# P10.3: picture sequences for videos, and the MP4 script.
add_test(NAME rubblesim_video
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_video.py"
        "$<TARGET_FILE:rubblesim>" "${CMAKE_SOURCE_DIR}"
        "${CMAKE_CURRENT_BINARY_DIR}/video")
set_tests_properties(rubblesim_video PROPERTIES LABELS gpu)

# P10.4: the demo video's pieces (the video itself takes a minute).
add_test(NAME rubblesim_demo_video_parts
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_demo_video_parts.py"
        "${CMAKE_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/demo_video_parts")
set_tests_properties(rubblesim_demo_video_parts PROPERTIES SKIP_RETURN_CODE 77)

# P10.5: the technical documents' links, modules and numbers.
add_test(NAME rubblesim_docs
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_docs.py" "${CMAKE_SOURCE_DIR}")

# P10.6: docs/results.md's three tables match the saved measurements.
add_test(NAME rubblesim_results_tables
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/scripts/results_tables.py" --check)
add_test(NAME rubblesim_results_reports
    COMMAND "${RUBBLESIM_PYTHON_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_results_tables.py"
        "${CMAKE_SOURCE_DIR}" "$<TARGET_FILE:rubblesim>")
