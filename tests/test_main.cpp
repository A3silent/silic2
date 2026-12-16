#include <exception>
#include <iostream>

void runSpatialWorldTests();
void runCameraLeanTests();
void runExplorationTests();
void runSimpleJsonTests();
void runMapTests();
void runMapNavigationTests();
void runSeedServiceTests();
void runRunStatsTests();
void runRunControllerTests();
void runEnemyGroundTests();

void runEncounterDirectorTests();
void runEnemyCombatTests();
void runAudioTests();
void runHudViewModelTests();
void runPlayerDamageTests();
void runPlayerRollTests();
void runAppInputTests();
void runAscensionTests();
void runRiftspineTests();
void runRiftspineArtTests();

int main() {
    try {
        runAppInputTests();
        runAscensionTests();
        runRiftspineTests();
        runRiftspineArtTests();
        runCameraLeanTests();
        runSpatialWorldTests();
        runExplorationTests();
        runSimpleJsonTests();
        runMapTests();
        runMapNavigationTests();
        runSeedServiceTests();
        runRunStatsTests();
        runRunControllerTests();
        runEnemyGroundTests();
        runEncounterDirectorTests();
        runEnemyCombatTests();
        runAudioTests();
        runHudViewModelTests();
        runPlayerDamageTests();
        runPlayerRollTests();
        std::cout << "All Silic2 tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Test failure: " << error.what() << '\n';
        return 1;
    }
}
