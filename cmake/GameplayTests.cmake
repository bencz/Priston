if(NOT BUILD_TESTING OR NOT PRISTON_BUILD_GAMEPLAY_TESTS)
    return()
endif()
if(NOT TARGET PristonClient)
    message(FATAL_ERROR "Gameplay regression tests require PRISTON_BUILD_CLIENT")
endif()

# Use the real client controllers and combat path, but a console entry point,
# no window, no connection and an empty asset directory. This is opt-in because
# the legacy client is still linked as one application rather than a library.
priston_add_game_executable(PristonCompanionSkillTests Client)
get_target_property(client_libraries PristonClient LINK_LIBRARIES)
target_link_libraries(PristonCompanionSkillTests PRIVATE ${client_libraries})
target_sources(PristonCompanionSkillTests PRIVATE
    "${PROJECT_SOURCE_DIR}/tests/CompanionSkillTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/TransportClientTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/SkillInfoTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/AnimationSkillTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ShopPurchaseTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ParticleResourceTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ParticleLifetimeTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/SkillCastVisualTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ActorInterpolationTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/RemotePlaybackTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/WeatherTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/RainTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ClassSkillAssetsTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ChainLightningTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ExperienceTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/MorionFieldTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/MonsterSoundTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/MonsterParticleTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ItemOrganizationTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ArmorModelTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ClassIdentityTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/CharacterRecordTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ArmorContentTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/WikiRobesTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/WikiEquipmentTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/WikiAccessoriesTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/WikiMeleeWeaponsTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/WikiRangedWeaponsTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/WikiMagicWeaponsTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/WeaponHandednessTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/EquipmentPlacementTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/BgmTransitionTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/AudioMixerTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/WeatherLightingTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/LampProjectionTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/WorldItemTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ActorModelTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/OpeningTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/LoginReplyTests.cpp"
    "${PROJECT_SOURCE_DIR}/tests/ModelLoadingTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/Server/database/ServerPersistence.cpp")
target_compile_definitions(PristonCompanionSkillTests PRIVATE PRISTON_TEST_CLIENT_ROOT="${PRISTON_TEST_CLIENT_DIR}")
set_target_properties(PristonCompanionSkillTests PROPERTIES
    WIN32_EXECUTABLE FALSE
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests/$<0:>")
file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets")
add_test(NAME companion-skills COMMAND PristonCompanionSkillTests)
add_test(NAME skill-info COMMAND PristonCompanionSkillTests --skill-info)
set_tests_properties(skill-info PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 60)
add_test(NAME world-items COMMAND PristonCompanionSkillTests --world-items)
add_test(NAME actor-models COMMAND PristonCompanionSkillTests --actor-models)
add_test(NAME opening-loading COMMAND PristonCompanionSkillTests --opening-loading)
add_test(NAME login-replies COMMAND PristonCompanionSkillTests --login-replies)
add_test(NAME model-loading-client COMMAND PristonCompanionSkillTests --model-loading)
set_tests_properties(model-loading-client PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
set_tests_properties(opening-loading PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
set_tests_properties(login-replies PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
set_tests_properties(actor-models PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
set_tests_properties(world-items PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
set_tests_properties(companion-skills PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)

add_test(NAME chain-lightning COMMAND PristonCompanionSkillTests --chain-lightning)
add_test(NAME audio-mixer COMMAND PristonCompanionSkillTests --audio-mixer)
set_tests_properties(audio-mixer PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 60)
add_test(NAME bgm-transitions COMMAND PristonCompanionSkillTests --bgm-transitions)
set_tests_properties(bgm-transitions PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 30)
add_test(NAME weather-lighting COMMAND PristonCompanionSkillTests --weather-lighting)
add_test(NAME lamp-projection COMMAND PristonCompanionSkillTests --lamp-projection)
set_tests_properties(lamp-projection PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
set_tests_properties(weather-lighting PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 60)
set_tests_properties(chain-lightning PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)

add_test(NAME animation-skills COMMAND PristonCompanionSkillTests --animation-skills)
set_tests_properties(animation-skills PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 30)
add_test(NAME shop-purchases COMMAND PristonCompanionSkillTests --shop-purchases)
set_tests_properties(shop-purchases PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
add_test(NAME particle-lifetime COMMAND PristonCompanionSkillTests --particle-lifetime)
set_tests_properties(particle-lifetime PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 30)
add_test(NAME actor-interpolation COMMAND PristonCompanionSkillTests --actor-interpolation)
add_test(NAME remote-playback COMMAND PristonCompanionSkillTests --remote-playback)
add_test(NAME weather COMMAND PristonCompanionSkillTests --weather)
add_test(NAME rain COMMAND PristonCompanionSkillTests --rain)
add_test(NAME skill-cast-visuals COMMAND PristonCompanionSkillTests --skill-cast-visuals)
set_tests_properties(skill-cast-visuals PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 30)
add_test(NAME particle-resources COMMAND PristonCompanionSkillTests --particle-resources)
set_tests_properties(particle-resources PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
add_test(NAME class-skill-assets COMMAND PristonCompanionSkillTests --class-skill-assets)
set_tests_properties(class-skill-assets PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 60)
add_test(NAME experience COMMAND PristonCompanionSkillTests --experience)
set_tests_properties(experience PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
add_test(NAME morion-fields COMMAND PristonCompanionSkillTests --morion-fields)
set_tests_properties(morion-fields PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 30)
add_test(NAME monster-sounds COMMAND PristonCompanionSkillTests --monster-sounds)
set_tests_properties(monster-sounds PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 30)
add_test(NAME monster-particles COMMAND PristonCompanionSkillTests --monster-particles)
set_tests_properties(monster-particles PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 60)

add_test(NAME item-organization-client COMMAND PristonCompanionSkillTests --item-organization)
set_tests_properties(item-organization-client PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
add_test(NAME armor-models COMMAND PristonCompanionSkillTests --armor-models)
set_tests_properties(armor-models PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 600)
add_test(NAME class-identity COMMAND PristonCompanionSkillTests --class-identity)
set_tests_properties(class-identity PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
add_test(NAME character-record COMMAND PristonCompanionSkillTests --character-record)
set_tests_properties(character-record PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
add_test(NAME armor-content COMMAND PristonCompanionSkillTests --armor-content)
set_tests_properties(armor-content PROPERTIES
    WORKING_DIRECTORY "${PRISTON_TEST_CLIENT_DIR}" TIMEOUT 120)

add_test(NAME weapon-handedness COMMAND PristonCompanionSkillTests --weapon-handedness)
set_tests_properties(weapon-handedness PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)

add_test(NAME transport-client COMMAND PristonCompanionSkillTests --transport-client)
set_tests_properties(transport-client PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 120)

add_test(NAME equipment-placement COMMAND PristonCompanionSkillTests --equipment-placement)
set_tests_properties(equipment-placement PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)

foreach(category robes equipment accessories melee-weapons ranged-weapons magic-weapons)
    add_test(NAME wiki-${category}-client COMMAND PristonCompanionSkillTests --wiki-${category})
    set_tests_properties(wiki-${category}-client PROPERTIES
        WORKING_DIRECTORY "${PRISTON_TEST_SERVER_DIR}" TIMEOUT 60)
endforeach()

# Exercise the server-only spawn/authentication branches, not their client stubs.
if(TARGET PristonServer)
    priston_add_server_console_executable(PristonServerItemUseTests)
    target_sources(PristonServerItemUseTests PRIVATE
        "${PROJECT_SOURCE_DIR}/tests/ServerItemUseTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/ModelLoadingTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/ActorNameTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/BlessCastleStateTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/PerfectItemTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/CombatRulesTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/ServerSessionTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/ServerTickTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/TransportTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/LoginVerificationTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/AssassinSkillServerTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/ShamanSkillServerTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/SkillLevelServerTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/ChangeJob5QuestTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/EliteQuestTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/DropTableTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/MartialArtistSkillServerTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/TierFiveSkillServerTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/ItemOrganizationTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/WikiRobesTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/WikiEquipmentTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/WikiAccessoriesTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/WikiMeleeWeaponsTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/WikiRangedWeaponsTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/WikiMagicWeaponsTests.cpp")
    target_compile_definitions(PristonServerItemUseTests PRIVATE PRISTON_TEST_CLIENT_ROOT="${PRISTON_TEST_CLIENT_DIR}")
    set_target_properties(PristonServerItemUseTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests/$<0:>")
    add_test(NAME server-item-use COMMAND PristonServerItemUseTests)
    add_test(NAME model-loading-server COMMAND PristonServerItemUseTests --model-loading)
    set_tests_properties(model-loading-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    set_tests_properties(server-item-use PROPERTIES
        WORKING_DIRECTORY "${PRISTON_TEST_SERVER_DIR}" TIMEOUT 180)
    add_test(NAME actor-names-server COMMAND PristonServerItemUseTests --actor-names)
    set_tests_properties(actor-names-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    add_test(NAME bless-castle-state-server COMMAND PristonServerItemUseTests --bless-castle-state)
    set_tests_properties(bless-castle-state-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    add_test(NAME perfect-items-server COMMAND PristonServerItemUseTests --perfect-items)
    set_tests_properties(perfect-items-server PROPERTIES
        WORKING_DIRECTORY "${PRISTON_TEST_SERVER_DIR}" TIMEOUT 120)
    add_test(NAME combat-rules COMMAND PristonServerItemUseTests --combat-rules)
    set_tests_properties(combat-rules PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(TARGET PristonBalanceModel AND Python3_Interpreter_FOUND)
        add_test(NAME balance-model COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tools/tests/test_balance_model.py" "$<TARGET_FILE:PristonBalanceModel>")
        set_tests_properties(balance-model PROPERTIES WORKING_DIRECTORY "${PRISTON_TEST_SERVER_DIR}" TIMEOUT 120)
    endif()
    if(TARGET PristonFieldSpawns AND Python3_Interpreter_FOUND)
        add_test(NAME field-spawns COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/tools/tests/test_field_spawns.py" "$<TARGET_FILE:PristonFieldSpawns>")
        set_tests_properties(field-spawns PROPERTIES WORKING_DIRECTORY "${PRISTON_TEST_SERVER_DIR}" TIMEOUT 300)
    endif()
    add_test(NAME transport-server COMMAND PristonServerItemUseTests --transport-server)
    set_tests_properties(transport-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 120)
    file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/tests/login-verification")
    add_test(NAME login-verification COMMAND PristonServerItemUseTests --login-verification)
    set_tests_properties(login-verification PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/login-verification" TIMEOUT 120)
    add_test(NAME server-tick COMMAND PristonServerItemUseTests --server-tick)
    set_tests_properties(server-tick PROPERTIES WORKING_DIRECTORY "${PRISTON_TEST_SERVER_DIR}" TIMEOUT 300)
    add_test(NAME server-sessions COMMAND PristonServerItemUseTests --sessions)
    set_tests_properties(server-sessions PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    add_test(NAME assassin-skills-server COMMAND PristonServerItemUseTests --assassin-skills)
    set_tests_properties(assassin-skills-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    add_test(NAME skill-levels-server COMMAND PristonServerItemUseTests --skill-levels)
    set_tests_properties(skill-levels-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    add_test(NAME shaman-skills-server COMMAND PristonServerItemUseTests --shaman-skills)
    set_tests_properties(shaman-skills-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    add_test(NAME martial-artist-skills-server COMMAND PristonServerItemUseTests --martial-artist-skills)
    set_tests_properties(martial-artist-skills-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    add_test(NAME tier-five-skills-server COMMAND PristonServerItemUseTests --tier-five-skills)
    set_tests_properties(tier-five-skills-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    add_test(NAME changejob5-quest-server COMMAND PristonServerItemUseTests --changejob5-quest)
    set_tests_properties(changejob5-quest-server PROPERTIES
        WORKING_DIRECTORY "${PRISTON_TEST_SERVER_DIR}" TIMEOUT 60)
    add_test(NAME elite-quest-server COMMAND PristonServerItemUseTests --elite-quest)
    set_tests_properties(elite-quest-server PROPERTIES
        WORKING_DIRECTORY "${PRISTON_TEST_SERVER_DIR}" TIMEOUT 60)
    add_test(NAME drop-tables-server COMMAND PristonServerItemUseTests --drop-tables)
    set_tests_properties(drop-tables-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    add_test(NAME server-exp-totals COMMAND PristonServerItemUseTests --exp-totals)
    set_tests_properties(server-exp-totals PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    add_test(NAME item-organization-server COMMAND PristonServerItemUseTests --item-organization)
    set_tests_properties(item-organization-server PROPERTIES
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets" TIMEOUT 30)
    foreach(category robes equipment accessories melee-weapons ranged-weapons magic-weapons)
        add_test(NAME wiki-${category}-server COMMAND PristonServerItemUseTests --wiki-${category})
        set_tests_properties(wiki-${category}-server PROPERTIES
            WORKING_DIRECTORY "${PRISTON_TEST_SERVER_DIR}" TIMEOUT 60)
    endforeach()
endif()

add_executable(PristonServerTickMetricsTests "${PROJECT_SOURCE_DIR}/tests/ServerTickMetricsTests.cpp")
target_include_directories(PristonServerTickMetricsTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonServerTickMetricsTests PRIVATE PristonBuildOptions)
add_test(NAME server-tick-metrics COMMAND PristonServerTickMetricsTests)
add_executable(PristonServerTickScheduleTests "${PROJECT_SOURCE_DIR}/tests/ServerTickScheduleTests.cpp")
target_include_directories(PristonServerTickScheduleTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonServerTickScheduleTests PRIVATE PristonBuildOptions)
add_test(NAME server-tick-schedule COMMAND PristonServerTickScheduleTests)
