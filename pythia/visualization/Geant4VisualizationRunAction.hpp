#pragma once

#include <G4UserRunAction.hh>

#include <memory>
#include <string>

class G4Run;
class G4VisExecutive;

class Geant4VisualizationRunAction final : public G4UserRunAction {
  public:
    explicit Geant4VisualizationRunAction(std::string macroPath);
    ~Geant4VisualizationRunAction() override;

    void BeginOfRunAction(const G4Run* run) override;
    
  private:
    std::string m_macroPath;
    std::unique_ptr<G4VisExecutive> m_visManager;
};