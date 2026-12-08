
#include "Geant4VisualizationRunAction.hpp"

#include <G4Run.hh>
#include <G4UImanager.hh>
#include <G4VisExecutive.hh>

#include <stdexcept>
#include <utility>

Geant4VisualizationRunAction::Geant4VisualizationRunAction(
    std::string macroPath)
    : m_macroPath(std::move(macroPath)) {}

Geant4VisualizationRunAction::~Geant4VisualizationRunAction() = default;

void Geant4VisualizationRunAction::BeginOfRunAction(const G4Run*) {

    // ACTS starts one Geant4 run per event, so initialize the viewer once.
    if (m_visManager) {
        return;
    }

    m_visManager = std::make_unique<G4VisExecutive>();
    m_visManager->Initialize();

    auto* uiManager = G4UImanager::GetUIpointer();

    if (uiManager == nullptr) {
        throw std::runtime_error(
            "Geant4 UI manager is unavailable");
    }

    const auto command = "/control/execute " + m_macroPath;

    if (uiManager->ApplyCommand(command) != 0) {
        throw std::runtime_error(
            "Failed to execute visualization macro " + m_macroPath);
    }
}
