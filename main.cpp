#include "G4RunManagerFactory.hh"
#include "G4UImanager.hh"
#include "G4UIExecutive.hh"
#include "G4VisExecutive.hh"

#include "G4VUserDetectorConstruction.hh"
#include "G4VUserActionInitialization.hh"
#include "G4VUserPrimaryGeneratorAction.hh"
#include "G4UserRunAction.hh"
#include "G4UserEventAction.hh"
#include "G4UserSteppingAction.hh"

#include "G4NistManager.hh"
#include "G4Box.hh"
#include "G4LogicalVolume.hh"
#include "G4PVPlacement.hh"
#include "G4SystemOfUnits.hh"
#include "FTFP_BERT.hh"
#include "G4ParticleGun.hh"
#include "G4ParticleTable.hh"
#include "G4ParticleDefinition.hh"
#include "G4AnalysisManager.hh"
#include "G4Step.hh"
#include "Randomize.hh"

class MyDetectorConstruction;
class MyActionInitialization;
class MyPrimaryGeneratorAction;
class MyRunAction;
class MyEventAction;
class MySteppingAction;

class MyDetectorConstruction : public G4VUserDetectorConstruction
{
public:
    G4VPhysicalVolume* Construct() override;
    G4LogicalVolume* GetScoringVolume() const { return fScoringVolume; }

private:
    G4LogicalVolume* fScoringVolume = nullptr;
};

G4VPhysicalVolume* MyDetectorConstruction::Construct()
{
    G4NistManager* nist = G4NistManager::Instance();
    G4Material* world_mat = nist->FindOrBuildMaterial("G4_AIR");
    G4Material* target_mat = nist->FindOrBuildMaterial("G4_CONCRETE");
    G4Material* detector_mat = nist->FindOrBuildMaterial("G4_PLASTIC_SC_VINYLTOLUENE");

    G4Box* solidWorld = new G4Box("WorldSolid", 5*m, 5*m, 5*m);
    G4LogicalVolume* logicWorld = new G4LogicalVolume(solidWorld, world_mat, "WorldLV");
    G4VPhysicalVolume* physWorld = new G4PVPlacement(0, G4ThreeVector(), logicWorld, "World", 0, false, 0);

    G4Box* solidTarget = new G4Box("TargetSolid", 1*m, 1*m, 0.5*m);
    G4LogicalVolume* logicTarget = new G4LogicalVolume(solidTarget, target_mat, "TargetLV");
    new G4PVPlacement(0, G4ThreeVector(), logicTarget, "Target", logicWorld, false, 0);

    G4Box* solidDetector = new G4Box("DetectorSolid", 1.5*m, 1.5*m, 1*cm);
    fScoringVolume = new G4LogicalVolume(solidDetector, detector_mat, "DetectorLV");

    new G4PVPlacement(0, G4ThreeVector(0, 0, -1.0*m), fScoringVolume, "Detector1", logicWorld, false, 0);
    new G4PVPlacement(0, G4ThreeVector(0, 0, 1.0*m), fScoringVolume, "Detector2", logicWorld, false, 1);

    return physWorld;
}

class MyPrimaryGeneratorAction : public G4VUserPrimaryGeneratorAction
{
public:
    void GeneratePrimaries(G4Event* anEvent) override;
private:
    G4ParticleGun* fParticleGun = new G4ParticleGun(1);
};

void MyPrimaryGeneratorAction::GeneratePrimaries(G4Event* anEvent)
{
    G4ParticleTable* particleTable = G4ParticleTable::GetParticleTable();
    G4ParticleDefinition* particle = particleTable->FindParticle("mu-");
    fParticleGun->SetParticleDefinition(particle);
    fParticleGun->SetParticleEnergy(4.0*GeV);
    fParticleGun->SetParticleMomentumDirection(G4ThreeVector(0., 0., 1.));
    G4double size = 1.5 * m;
    G4double x0 = size * (G4UniformRand() - 0.5);
    G4double y0 = size * (G4UniformRand() - 0.5);
    fParticleGun->SetParticlePosition(G4ThreeVector(x0, y0, -2.0*m));
    fParticleGun->GeneratePrimaryVertex(anEvent);
}

class MyRunAction : public G4UserRunAction
{
public:
    MyRunAction();
    ~MyRunAction() override = default;
    void BeginOfRunAction(const G4Run* aRun) override;
    void EndOfRunAction(const G4Run* aRun) override;
};

MyRunAction::MyRunAction()
{
    auto analysisManager = G4AnalysisManager::Instance();
    analysisManager->SetVerboseLevel(1);
    analysisManager->CreateNtuple("Hits", "Detector Hits");
    analysisManager->CreateNtupleIColumn("EventID");
    analysisManager->CreateNtupleIColumn("TrackID");
    analysisManager->CreateNtupleIColumn("DetectorID");
    analysisManager->CreateNtupleDColumn("x_m");
    analysisManager->CreateNtupleDColumn("y_m");
    analysisManager->CreateNtupleDColumn("z_m");
    analysisManager->FinishNtuple();
}

void MyRunAction::BeginOfRunAction(const G4Run*)
{
    G4AnalysisManager::Instance()->OpenFile("results.csv");
}

void MyRunAction::EndOfRunAction(const G4Run*)
{
    G4AnalysisManager::Instance()->Write();
    G4AnalysisManager::Instance()->CloseFile();
}

class MyEventAction : public G4UserEventAction
{
public:
    void EndOfEventAction(const G4Event* anEvent) override;
};

void MyEventAction::EndOfEventAction(const G4Event* anEvent)
{
    if (anEvent->GetEventID() % 1000 == 0) {
        G4cout << "---> End of Event: " << anEvent->GetEventID() << G4endl;
    }
}

class MySteppingAction : public G4UserSteppingAction
{
public:
    MySteppingAction(MyDetectorConstruction* det) : fDetectorConstruction(det) {}
    ~MySteppingAction() override = default;
    void UserSteppingAction(const G4Step* step) override;
private:
    MyDetectorConstruction* fDetectorConstruction;
    G4LogicalVolume* fScoringVolume = nullptr;
};

void MySteppingAction::UserSteppingAction(const G4Step* step)
{
    if (!fScoringVolume) {
        fScoringVolume = fDetectorConstruction->GetScoringVolume();
    }
    if (step->GetPreStepPoint()->GetTouchableHandle()->GetVolume()->GetLogicalVolume() != fScoringVolume) {
        return;
    }

    auto analysisManager = G4AnalysisManager::Instance();
    analysisManager->FillNtupleIColumn(0, G4RunManager::GetRunManager()->GetCurrentEvent()->GetEventID());
    analysisManager->FillNtupleIColumn(1, step->GetTrack()->GetTrackID());
    analysisManager->FillNtupleIColumn(2, step->GetPreStepPoint()->GetTouchableHandle()->GetCopyNumber());
    G4ThreeVector pos = step->GetPreStepPoint()->GetPosition();
    analysisManager->FillNtupleDColumn(3, pos.x()/m);
    analysisManager->FillNtupleDColumn(4, pos.y()/m);
    analysisManager->FillNtupleDColumn(5, pos.z()/m);
    analysisManager->AddNtupleRow();

    step->GetTrack()->SetTrackStatus(fStopAndKill);
}

class MyActionInitialization : public G4VUserActionInitialization
{
public:
    MyActionInitialization(MyDetectorConstruction* det) : fDetConstruction(det) {}
    ~MyActionInitialization() override = default;
    void Build() const override;
private:
    MyDetectorConstruction* fDetConstruction;
};

void MyActionInitialization::Build() const
{
    SetUserAction(new MyPrimaryGeneratorAction);
    SetUserAction(new MyRunAction);
    SetUserAction(new MyEventAction);
    SetUserAction(new MySteppingAction(fDetConstruction));
}

int main(int argc, char** argv)
{
    auto* runManager = G4RunManagerFactory::CreateRunManager(G4RunManagerType::Default);

    auto* detConstruction = new MyDetectorConstruction();
    runManager->SetUserInitialization(detConstruction);
    runManager->SetUserInitialization(new FTFP_BERT());
    runManager->SetUserInitialization(new MyActionInitialization(detConstruction));

    runManager->Initialize();

    G4UIExecutive* ui = nullptr;
    if (argc == 1) {
        ui = new G4UIExecutive(argc, argv);
    }

    G4VisManager* visManager = new G4VisExecutive;
    visManager->Initialize();
    
    G4UImanager* UImanager = G4UImanager::GetUIpointer();

    if (ui) {
        UImanager->ApplyCommand("/control/execute ../vis.mac");
        ui->SessionStart();
        delete ui;
    }
    else {
        G4String command = "/control/execute ";
        G4String fileName = argv[1];
        UImanager->ApplyCommand(command + fileName);
    }

    delete visManager;
    delete runManager;
    return 0;
}
