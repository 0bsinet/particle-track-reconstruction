/**
 * @file OddGeant4Simulation.cc
 * @brief Standalone HL-LHC fast tracking simulation using Pythia8, OpenDataDetector, and Geant4.
 *
 * Physics & Detector Setup:
 *   - Hard process : pp -> ttbar at sqrt(s) = 14 TeV (1 per event)
 *   - Pile-up      : SoftQCD minimum-bias events (Poisson <mu> = 200)
 *   - Vertex spread: Gaussian (12.5 um x 12.5 um x 50.0 mm, dt = 0 ns)
 *   - Detector     : OpenDataDetector (DD4hep XML + ROOT material map) in a 2 T Bz field
 *
 * Sequencer Whiteboard Flow:
 *   [Reader]    EventGenerator       --> "hepmc3_event"
 *   [Algorithm] HepMC3InputConverter --> "mc_truth_particles", "mc_truth_vertices"
 *   [Algorithm] FatrasSimulation     --> "sim_particles", "sim_hits"
 *   [Writer]    CsvParticleWriter   <-- "sim_particles" (writes one CSV file per event
 *                                         under ./hllhc_cpp_output/)
 *
 * Runtime Prerequisites:
 *   source /path/to/project/pythia/build/acts/this_acts_withdeps.sh
 *   export ODD_DIR="$ODD_PATH"
 *   export PYTHIA8DATA="$PWD/pythia/pythia8318/share/Pythia8/xmldoc"
 */

#include <iostream>
#include <memory>
#include <vector>
#include <cstdlib>
#include <string>
#include <filesystem>
#include <stdexcept>

// ACTS Core 
#include "Acts/Definitions/Units.hpp"
#include "Acts/MagneticField/ConstantBField.hpp"
#include "Acts/Geometry/GeometryContext.hpp"
#include "Acts/Geometry/TrackingGeometry.hpp"
#include "Acts/Utilities/Logger.hpp"

// ACTS Examples Framework & Random Numbers
#include "ActsExamples/Framework/RandomNumbers.hpp"
#include "ActsExamples/Framework/Sequencer.hpp"

// Generators
#include "ActsExamples/Generators/EventGenerator.hpp"
#include "ActsExamples/Utilities/MultiplicityGenerators.hpp"
#include "ActsExamples/Generators/Pythia8ProcessGenerator.hpp"
#include "ActsExamples/Utilities/VertexGenerators.hpp"

// OpenDataDetector / DD4hep & Material
#include "ActsExamples/DD4hepDetector/DD4hepDetector.hpp"
#include "ActsPlugins/Root/RootMaterialDecorator.hpp"

// Geant4 Simulation & CSV Output
#include "ActsExamples/Geant4/Geant4Simulation.hpp"
#include "ActsExamples/Geant4/Geant4Manager.hpp"
#include <G4RunManager.hh>
#include <G4UIExecutive.hh>
#include "ActsExamples/Io/Csv/CsvParticleWriter.hpp"
#include "ActsExamples/Io/HepMC3/HepMC3InputConverter.hpp"

// Visualization 
#include "visualization/Geant4VisualizationRunAction.hpp"

int main(int argc, char** argv) {
  using namespace Acts::UnitConstants;

  // Initialize the ACTS Execution Sequencer
  ActsExamples::Sequencer::Config seqConfig; 
  seqConfig.events = 1; // Number of events to run
  seqConfig.numThreads = 1;
  ActsExamples::Sequencer sequencer(seqConfig);

  //Shared random number service required by EventGenerator and Fatras
  ActsExamples::RandomNumbers::Config rndCfg;
  rndCfg.seed = 42;
  auto randomNumbers = std::make_shared<ActsExamples::RandomNumbers>(rndCfg);

  // Configure Pythia8 for the Hard Process 
  ActsExamples::Pythia8Generator::Config hardProcessConfig;
  hardProcessConfig.pdgBeam0 = Acts::PdgParticle::eProton;
  hardProcessConfig.pdgBeam1 = Acts::PdgParticle::eProton;
  hardProcessConfig.cmsEnergy = 14000.0 * GeV;
  hardProcessConfig.settings = {
    "Top:gg2ttbar = on",
    "Top:qqbar2ttbar = on",
    "Next:numberShowInfo = 0",
    "Next:numberShowProcess = 0"
  };

  // Configure Pythia8 for Pile-up
  ActsExamples::Pythia8Generator::Config pileupConfig;
  pileupConfig.pdgBeam0 = Acts::PdgParticle::eProton;
  pileupConfig.pdgBeam1 = Acts::PdgParticle::eProton;
  pileupConfig.cmsEnergy = 14000.0 * GeV;
  pileupConfig.settings = {
    "SoftQCD:all = on",
    "ParticleDecays:limitTau0 = on",
    "ParticleDecays:tau0Max = 10.0"
  };

  // Configure the Gaussian Luminous Region Vertex Smearing
  ActsExamples::GaussianPrimaryVertexPositionGenerator vertexConfig;
  vertexConfig.stddev = {12.5 * um, 12.5 * um, 50.0 * mm, 0.0 * ns};

  // Combine Hard Process and Pile-Up into an Event Generator
  ActsExamples::EventGenerator::Config evGenConfig;
  evGenConfig.outputEvent = "hepmc3_event";
  evGenConfig.randomNumbers = randomNumbers;

  // Add Hard Process component (exactly 1 per event)
  evGenConfig.generators.push_back({
    std::make_shared<ActsExamples::FixedMultiplicityGenerator>(1),
    std::make_shared<ActsExamples::GaussianPrimaryVertexPositionGenerator>(vertexConfig),
    std::make_shared<ActsExamples::Pythia8Generator>(hardProcessConfig, Acts::Logging::INFO)
  });

  // Add Pile-up component (Poisson distribution center at mu = 10)
  evGenConfig.generators.push_back({
    std::make_shared<ActsExamples::PoissonMultiplicityGenerator>(10.0),
    std::make_shared<ActsExamples::GaussianPrimaryVertexPositionGenerator>(vertexConfig),
    std::make_shared<ActsExamples::Pythia8Generator>(pileupConfig, Acts::Logging::INFO)
  });

  sequencer.addReader(
    std::make_shared<ActsExamples::EventGenerator>
      (evGenConfig, Acts::Logging::INFO));

  ActsExamples::HepMC3InputConverter::Config converterConfig;
  converterConfig.inputEvent = "hepmc3_event";
  converterConfig.outputParticles = "mc_truth_particles";
  converterConfig.outputVertices = "mc_truth_vertices";

  sequencer.addAlgorithm(
    std::make_shared<ActsExamples::HepMC3InputConverter>(converterConfig));

  // Initialize OpenDataDetector Geometry natively via DD4hepDetector
  const char* oddDirEnv = std::getenv("ODD_DIR");
  std::string oddDir = 
    oddDirEnv ? oddDirEnv: "./OpenDataDetector";

  ActsPlugins::RootMaterialDecorator::Config matCfg;
  matCfg.fileName = oddDir + "/data/odd-material-maps.root";
  auto materialDecorator = std::make_shared<ActsPlugins::RootMaterialDecorator>(matCfg, Acts::Logging::INFO);

  ActsExamples::DD4hepDetector::Config dd4hepCfg;
  dd4hepCfg.logLevel = Acts::Logging::INFO;
  dd4hepCfg.dd4hepLogLevel = Acts::Logging::WARNING;
  dd4hepCfg.xmlFileNames = {oddDir + "/xml/OpenDataDetector.xml"};
  dd4hepCfg.materialDecorator = materialDecorator;

  // Keep 'detector' alive for the entire sequencer.run() call
  auto detector = std::make_shared<ActsExamples::DD4hepDetector>(dd4hepCfg);
  std::shared_ptr<const Acts::TrackingGeometry> trackingGeometry = detector->trackingGeometry();

  // Define magnetic field and tracking simulation (w)
  auto bField = std::make_shared<Acts::ConstantBField>(Acts::Vector3(0.0, 0.0, 2.0 * T));

  ActsExamples::Geant4Simulation::Config g4Config;
  g4Config.inputParticles = "mc_truth_particles";
  g4Config.outputParticles = "sim_particles";
  g4Config.outputSimHits = "sim_hits";
  g4Config.detector = detector;
  g4Config.magneticField = bField;
  g4Config.randomNumbers = randomNumbers;

  auto geant4Simulation = 
    std::make_shared<ActsExamples::Geant4Simulation>(g4Config);

  // ACT's Geant4 run manager
  auto geant4Handle = ActsExamples::Geant4Manager::instance().currentHandle();
  if (!geant4Handle) {
    throw std::runtime_error("ACTS did not create a Geant4 Run manager");
  }

  // Attach the visualization action to the existing run manager
  geant4Handle->runManager->SetUserAction(
    new Geant4VisualizationRunAction(
      "pythia/visualization/odd_event.mac"));
  
  sequencer.addAlgorithm(geant4Simulation);

  // Write the simulated particles to one CSV file per event
  ActsExamples::CsvParticleWriter::Config writerConfig;
  writerConfig.inputParticles = "sim_particles";
  writerConfig.outputDir = "./hllhc_vis_output";
  std::filesystem::create_directories(writerConfig.outputDir);
  writerConfig.outputStem = "particles";

  sequencer.addWriter(std::make_shared<ActsExamples::CsvParticleWriter>(writerConfig, Acts::Logging::INFO));

  // Execute the full simulation pipeline
  return sequencer.run();

  // Keep the interaction open after the sequencer finishes
  const int result = sequencer.run();

  if (std::getenv("ODD_G4_VIS_INTERACTIVE") != nullptr) {
    G4UIExecutive ui (argc, argv);
    ui.SessionStart();
  }

  return result;
}

