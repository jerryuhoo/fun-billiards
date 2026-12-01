#include "../Source/Plugin.h"
#include "../Source/TableGeometry.h"
#include "../Source/UpdateCheck.h"
#include <cstdlib>
#include <iostream>
#include <stdexcept>

using namespace juce;
void check(bool p, const char* msg){if(!p) throw std::runtime_error(msg);}
std::unique_ptr<AudioProcessorEditor> makeTestEditor(rb::Processor& p) {
    // Isolate these offline tests from the user's saved "Check on Startup" preference.
    p.claimStartupUpdateCheck();
    return std::unique_ptr<AudioProcessorEditor>(p.createEditor());
}
void ready(rb::Processor& p) {
    for(int i=0;i<500 && p.busy.load();++i) Thread::sleep(10);
    check(!p.busy.load(),"Worker timeout");
}
rb::Capture saveLaneTake(rb::Processor& p) {
    const auto count=p.takeCount();
    check(p.saveLane(),"Save Take was rejected");ready(p);
    const auto history=p.history();
    check(history.size()==count+1 && history.back().file.existsAsFile(),"Save Take did not create exactly one WAV");
    return history.back();
}
std::shared_ptr<const rb::Clip> waitForLoopEdit(rb::Processor& p,const std::shared_ptr<const rb::Clip>& before) {
    for(int attempt=0;attempt<20 && p.latest()==before;++attempt) {
        Thread::sleep(30);Timer::callPendingTimersSynchronously();ready(p);
    }
    return p.latest();
}
struct Host final : AudioPlayHead {
    double ppq=.22;
    double bpm=120.;
    Optional<PositionInfo> getPosition() const override {
        PositionInfo info;
        info.setIsPlaying(true); info.setBpm(bpm);info.setPpqPosition(ppq);return info;
    }
};
void saveImage(Component& ed,const File& f, Rectangle<int> area={}, float scale=1.f) {
    auto stream=f.createOutputStream();
    check(stream && stream->setPosition(0) && stream->truncate().wasOk(),"Could not open screenshot for writing");
    auto screenshot=ed.createComponentSnapshot(area.isEmpty()?ed.getLocalBounds():area,true,scale);
    PNGImageFormat format; check(format.writeImageToStream(screenshot,*stream),"Could not save screenshot");
}
#include "LaneWorkflowRegression.inc"
#include "EmptySlotRegression.inc"
#include "LongBreakRegression.inc"
#include "Round2TakePreview.inc"
#include "RackAuditionTests.inc"
#include "Round2Export.inc"
#include "Round2Lifecycle.inc"
#include "Round2Transport.inc"
#include "Round2BreakImport.inc"
int main(int argc,char** argv) {
    try {
        ScopedJuceInitialiser_GUI setup;
        checkLaneWorkflowRegressions();
        verifyEmptySlotEngine();
        verifyEmptySlotProcessor();
        verifyLongBreakRegression();
        verifyTakePreviewPreservesLane();
        verifyBreakAuditionBoundaries();
        verifyRackAuditions();
        verifyRound2Export();
        verifyRound2Lifecycle();
        verifyRound2Transport();
        verifyRound2BreakImport();
        using UpdateStatus=rb::UpdateCheck::Status;
        check(rb::UpdateCheck::parseRelease(200,String("{\"tag_name\":\"v")+JucePlugin_VersionString+"\"}").status==UpdateStatus::current &&
              rb::UpdateCheck::parseRelease(200,"{\"tag_name\":\"v99.2.1\"}").status==UpdateStatus::available &&
              rb::UpdateCheck::parseRelease(200,"{\"tag_name\":\"v99.2.1-beta\"}").status==UpdateStatus::unavailable &&
              rb::UpdateCheck::parseRelease(404,"{}").status==UpdateStatus::noRelease &&
              rb::UpdateCheck::parseRelease(500,"{}").status==UpdateStatus::unavailable,
              "Update notices should distinguish a newer stable release from current, missing and failed results");
        const bool ctest=argc==2 && String(argv[1])=="--ctest";
        const auto temp=File::getSpecialLocation(File::tempDirectory);
        const auto out=ctest?temp.getChildFile("FunBilliards-smoke-"+Uuid().toString()):
                       argc>1?File::getCurrentWorkingDirectory().getChildFile(argv[1]):temp;
        check(out.createDirectory().wasOk(),"Could not create smoke test output directory");
        if(ctest) std::cout<<"Smoke test output: "<<out.getFullPathName()<<std::endl;
        File clipFile;
        {
            rb::Processor p;
            check(p.loadFactoryLane(2),"Could not load the preset navigation fixture");
            p.set(rb::kLanePanIds[0],47);
            for(int open=0;open<2;++open) {
                const auto editor=makeTestEditor(p);
                const auto* menu=dynamic_cast<ComboBox*>(editor->findChildWithID("lane-presets"));
                check(menu && menu->getTextWhenNothingSelected()=="Rust Ratchet" && p.get(rb::kLanePanIds[0])==47,
                      "Opening an editor must show the loaded factory preset and retain edits");
            }
            MemoryBlock state;p.getStateInformation(state);
            rb::Processor recalled;
            recalled.setStateInformation(state.getData(),int(state.getSize()));
            const auto editor=makeTestEditor(recalled);
            auto* next=dynamic_cast<TextButton*>(editor->findChildWithID("next-preset"));
            check(next && recalled.currentLanePreset().name=="Rust Ratchet","Project recall lost the preset name");
            next->onClick();
            check(recalled.currentLanePreset().name=="Neon Replies","Next must advance from the restored factory preset");

            const auto file=out.getNonexistentChildFile("Custom lane",".fbpreset");
            check(recalled.saveLanePreset(file) && recalled.currentLanePreset().name==file.getFileNameWithoutExtension(),
                  "Save As must remember the user preset only after writing the file");
            const auto xml=file.loadFileAsString();
            check(recalled.loadLanePreset(xml,"Rust Ratchet") && !recalled.loadLanePreset("bad","Wrong name") &&
                  recalled.currentLanePreset().name=="Rust Ratchet" && recalled.currentLanePreset().factoryIndex==-1,
                  "A user preset may share a factory name, and a failed load must preserve its identity");
            check(!recalled.saveLanePreset(file.getChildFile("invalid.fbpreset")) &&
                  recalled.currentLanePreset().name=="Rust Ratchet","A failed save must preserve the preset name");
            MemoryBlock custom;recalled.getStateInformation(custom);
            p.setStateInformation(custom.getData(),int(custom.getSize()));
            check(p.currentLanePreset().name=="Rust Ratchet" && p.currentLanePreset().factoryIndex==-1,
                  "A custom preset must remain custom after project recall");
            MemoryBlock unnamed;AudioProcessor::copyXmlToBinary(*p.state.copyState().createXml(),unnamed);
            p.setStateInformation(unnamed.getData(),int(unnamed.getSize()));
            check(p.currentLanePreset().name.isEmpty(),"Older projects must clear a previously displayed preset name");

            p.set("bpm",177);p.set("speed",2.f);p.set(rb::kLaneRhythmIds[4],2);p.set("lanesteps",7);
            ValueTree sparse("Ricochet"),angle("PARAM");
            angle.setProperty("id","angle",nullptr);angle.setProperty("value",42.f,nullptr);
            sparse.addChild(angle,-1,nullptr);
            MemoryBlock older;AudioProcessor::copyXmlToBinary(*sparse.createXml(),older);
            p.setStateInformation(older.getData(),int(older.getSize()));
            check(p.get("angle")==42 && p.get("steplane")==0 && p.get("breaktable")==0 &&
                  p.get("bpm")==120 && std::abs(p.get("speed")-1.18)<1.e-5 &&
                  p.get(rb::kLaneRhythmIds[4])==0 && p.laneStepCount()==16,
                  "Missing project parameters must restore defaults on a previously edited instance");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);p.set("steplane",0);p.set("sync",0);
            p.set("angle",-112);p.set("power",.8f);
            check(p.params().rack.railPockets && !p.params().rack.pocketSound && p.fire(false,22),
                  "Moving Balls should start with silent rail pockets");
            ready(p);
            const auto scratch=p.latest();
            check(scratch && scratch->take.scene.pocketAt[0]==0 && scratch->take.left.empty() &&
                  scratch->visualFrames>size_t(scratch->take.scene.gone[0]*48000.) && p.takeCount()==0,
                  "A clean silent scratch must still animate without creating a silent Take");
            AudioBuffer<float> buffer(2,256);MidiBuffer midi;p.processBlock(buffer,midi);
            check(p.playedSamples.load()==256 && buffer.getMagnitude(0,256)==0.f,
                  "A pocket-only shot must advance visuals without audio");
            auto ed=makeTestEditor(p);
            auto* pockets=dynamic_cast<TextButton*>(ed->findChildWithID("pockets-tab"));
            auto* sound=dynamic_cast<ToggleButton*>(ed->findChildWithID("pocket-sound"));
            check(pockets && sound,"Missing Free Table Pocket Sound controls");
            pockets->onClick();
            check(sound->isVisible() && !sound->getToggleState(),"Pocket Sound must be off in the Pockets panel");
            sound->setToggleState(true,sendNotificationSync);
            check(p.fire(false,22,true),"Could not replay the scratch with Pocket Sound");ready(p);
            check(p.latest()->take.scene.pocketAt==scratch->take.scene.pocketAt &&
                  p.latest()->take.audibleHits==1 && p.takeCount()==1,"A sounding pocket should be captured once");
            MemoryBlock state;p.getStateInformation(state);
            rb::Processor recall;recall.setStateInformation(state.getData(),int(state.getSize()));
            check(recall.params().rack.pocketSound && recall.resetFreeTable() && !recall.params().rack.pocketSound,
                  "Pocket Sound must persist in projects and reset to off");
            // This seed draws the same clean scratch as the manual shot above.
            constexpr uint32_t scratchSeed=24437;
            check(p.fire(true,scratchSeed),"Could not roll a shot with Pocket Sound");ready(p);
            check(p.get("angle")==-112 && p.latest()->take.scene.pocketAt[0]==0 && p.takeCount()==2,
                  "The dice should keep a pocket-only shot when its pocket is audible");
            sound->setToggleState(false,sendNotificationSync);
            check(p.fire(true,scratchSeed),"Could not roll a shot with silent pockets");ready(p);
            check(p.get("angle")!=-112 && p.latest()->take.audibleHits>0 && p.takeCount()==3,
                  "The dice must retry a silent scratch and record an audible shot");
        }
        {
            rb::Processor p; Host h; p.setPlayHead(&h);p.prepareToPlay(48000.,256);
            p.set("steplane",0);p.set("breaktable",0);
            AudioBuffer<float> buffer(2,256);MidiBuffer midi;
            p.processBlock(buffer,midi);
            check(p.tempo()==120,"Host didn't read BPM");
            check(p.getName()=="Fun Billiards" && p.state.state.hasType("Ricochet"),"Product rename broke the legacy state root");
            check(p.fire(false,85635),"Could not launch");ready(p);
            auto clip=p.latest();
            check(clip && clip->file.existsAsFile() && clip->file.getFileName().startsWith("Fun Billiards Take "),
                "Take WAV missing or not using the new product name");
            clipFile=clip->file;
            check(p.history().size()==1,"No history row");
            AudioFormatManager fm;fm.registerBasicFormats();
            std::unique_ptr<AudioFormatReader> reader(fm.createReaderFor(clipFile));
            check(reader && reader->bitsPerSample==24 && reader->numChannels==2 &&
                  reader->sampleRate==48000 && reader->lengthInSamples==int64(clip->take.left.size()),"Capture format mismatch");
            AudioBuffer<float> captured(2,int(reader->lengthInSamples));
            check(reader->read(&captured,0,captured.getNumSamples(),0,true,true),"WAV decode failed");
            for(int i=0;i<captured.getNumSamples();++i)
                check(std::abs(captured.getSample(0,i)-clip->take.left[size_t(i)])<=2e-7f,"WAV differs from preview source");
            p.processBlock(buffer,midi);
            check(p.playedSamples.load()==-2,"Shot should wait for grid");
            h.ppq=.245;p.processBlock(buffer,midi);
            check(p.playedSamples.load()==136,"Shot missed sample-accurate grid (120 samples into block)");
            double peak=0;
            size_t nextSample=136;
            for(int i=0;i<captured.getNumSamples()/256+3;++i) {
                h.ppq+=256./24000.;
                p.processBlock(buffer,midi);
                peak=std::max(peak,double(buffer.getMagnitude(0,0,256)));
                for(int j=0;j<256;++j,++nextSample) {
                    const float wantL=nextSample<clip->take.left.size()?clip->take.left[nextSample]:0.f;
                    const float wantR=nextSample<clip->take.right.size()?clip->take.right[nextSample]:0.f;
                    check(std::abs(wantL-buffer.getSample(0,j))<1e-7f &&
                          std::abs(wantR-buffer.getSample(1,j))<1e-7f,"Stereo playback differs from rendered samples");
                }
            }
            check(peak>.02,"No audible preview");
            check(p.playedSamples.load()==-1,"Preview didn't finish");
            check(clipFile.copyFileTo(out.getChildFile("Ricochet - Dry.wav")),"Dry demo copy failed");
            p.set("stutter",1);p.set("reverse",1);p.set("crush",1);p.set("ring",1);
            p.set("fxmix",.82f);p.set("chance",1);p.set("repeats",5);p.set("fxstep",2);p.set("ringhz",245);
            check(p.fire(false,85635),"Glitch shot blocked");ready(p);
            auto wet=p.latest();
            check(wet && wet->file.existsAsFile() && wet->take.left!=clip->take.left,"No distinct glitch take");
            check(wet->take.scene.hits.size()==clip->take.scene.hits.size(),"Glitch altered collision count");
            check(wet->take.scene.hits.front().glitched,"Hit did not trigger glitch modules");
            std::unique_ptr<AudioFormatReader> wetReader(fm.createReaderFor(wet->file));
            check(wetReader && wetReader->lengthInSamples==int64(wet->take.left.size()),"Glitch capture length mismatch");
            AudioBuffer<float> wetWav(2,int(wetReader->lengthInSamples));
            check(wetReader->read(&wetWav,0,wetWav.getNumSamples(),0,true,true),"Cannot read glitch WAV");
            for(int i=0;i<wetWav.getNumSamples();++i)
                check(std::abs(wetWav.getSample(0,i)-wet->take.left[size_t(i)])<=2e-7f &&
                      std::abs(wetWav.getSample(1,i)-wet->take.right[size_t(i)])<=2e-7f,"Glitch WAV differs from playback source");
            check(wet->file.copyFileTo(out.getChildFile("Ricochet - Glitch.wav")),"Glitch demo copy failed");
            auto ed=makeTestEditor(p);
            ed->setVisible(true);
            saveImage(*ed,out.getChildFile("Ricochet Fill.png"));
            p.loadSample(0,clipFile);
            p.set("sync",0); p.set("angle",120);
            check(p.fire(false),"Second shot blocked"); ready(p);
            check(p.materialLabel(0)==clipFile.getFileName(),"Asset assignment failed");
            check(p.history().size()==3,"Missing third take");
            p.processBlock(buffer,midi);check(p.playedSamples.load()==256,"Free mode should play immediately");
            p.stop();p.processBlock(buffer,midi);
            check(p.playedSamples.load()==-1 && buffer.getMagnitude(0,0,256)==0,"Stop didn't mute");
            MemoryBlock state;p.getStateInformation(state);
            {
                rb::Processor rebuilt;
                rebuilt.setStateInformation(state.getData(),int(state.getSize()));
                check(rebuilt.get("stutter")==1 && rebuilt.get("ring")==1 && rebuilt.get("fxstep")==2,"Glitch parameters not restored");
                check(rebuilt.history().empty(),"Temporary history must not be stored in project state");
                check(rebuilt.get("sync")==0 && rebuilt.get("angle")==120,"Parameters not restored");
                check(rebuilt.fire(false),"Could not verify restored imports");ready(rebuilt);
                check(rebuilt.materialLabel(0)==clipFile.getFileName(),"Asset path not restored");
                auto legacy=rebuilt.state.copyState();
                for(auto* id:rb::kGlitchIds) {
                    auto child=legacy.getChildWithProperty("id",id);
                    if(child.isValid()) legacy.removeChild(child,nullptr);
                }
                MemoryBlock old; AudioProcessor::copyXmlToBinary(*legacy.createXml(),old);
                rebuilt.setStateInformation(old.getData(),int(old.getSize()));
                check(!rebuilt.params().glitch.enabled() && rebuilt.get("angle")==120,
                      "Migrating older state must bypass glitch and preserve motion");
            }
            for(int i=0;i<rb::types;++i) {
                auto* preview=dynamic_cast<TextButton*>(ed->findChildWithID("sample-preview-"+String(i)));
                auto* load=dynamic_cast<TextButton*>(ed->findChildWithID("sample-load-"+String(i)));
                auto* restore=dynamic_cast<TextButton*>(ed->findChildWithID("sample-restore-"+String(i)));
                check(preview && load && restore && preview->isVisible() && load->isVisible() && restore->isVisible() &&
                      preview->getTitle()=="Preview "+String(rb::names[size_t(i)])+" sample" &&
                      preview->getTitle()==preview->getTooltip() && !preview->getBounds().intersects(load->getBounds()) &&
                      load->getButtonText().isEmpty() && restore->getButtonText().isEmpty() &&
                      load->getTooltip().startsWith("Load custom ") &&
                      restore->getTooltip().startsWith("Restore factory ") &&
                      load->getTitle()==load->getTooltip() && restore->getTitle()==restore->getTooltip() &&
                      !load->getBounds().intersects(restore->getBounds()),"Sample Rack icons or labels missing");
            }
            p.loadSample(1,clipFile);
            for(int i=0;i<250 && p.materialLabel(1)!=clipFile.getFileName();++i) Thread::sleep(4);
            check(p.materialLabel(1)==clipFile.getFileName(),"Second material test import did not finish");
            auto* restore=static_cast<TextButton*>(ed->findChildWithID("sample-restore-0"));
            restore->onClick();
            for(int i=0;i<250 && p.materialLabel(0)==clipFile.getFileName();++i) Thread::sleep(4);
            check(p.materialLabel(0)=="6 factory material hits" && p.materialLabel(1)==clipFile.getFileName() &&
                  clipFile.existsAsFile(),"Restore must change only the selected material, without deleting audio");
            const auto previewBlock=[&](TextButton& button,int material) {
                button.onClick();
                check(button.getToggleState() && p.previewingMaterial()==material,"Material preview did not show its stop state");
                for(int i=0;i<250;++i) {
                    p.processBlock(buffer,midi);
                    if(buffer.getMagnitude(0,256)>0.f) return;
                    Thread::sleep(4);
                }
                check(false,"Material preview did not reach the audio output");
            };
            auto& glassPreview=*static_cast<TextButton*>(ed->findChildWithID("sample-preview-0"));
            previewBlock(glassPreview,0);
            AudioBuffer<float> materialSound;materialSound.makeCopyOf(buffer);
            glassPreview.onClick();p.processBlock(buffer,midi);
            check(p.previewingMaterial()==-1 && !glassPreview.getToggleState() && buffer.getMagnitude(0,256)==0.f,
                  "Clicking the material preview again did not stop it");
            p.set("palette",1);previewBlock(glassPreview,0);
            check(!std::equal(materialSound.getReadPointer(0),materialSound.getReadPointer(0)+256,buffer.getReadPointer(0)),
                  "Factory preview ignored the selected Sound Bank");

            const auto sampleFile=out.getNonexistentChildFile("Replacement preview fixture",".wav");
            auto sampleStream=sampleFile.createOutputStream();
            WavAudioFormat wav;
            std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(sampleStream.get(),48000,2,24,{},0));
            check(writer!=nullptr,"Replacement preview fixture writer could not be created");
            sampleStream.release();
            AudioBuffer<float> fixture(2,512);
            for(int i=0;i<fixture.getNumSamples();++i) {
                fixture.setSample(0,i,.25f);fixture.setSample(1,i,-.375f);
            }
            check(writer->writeFromAudioSampleBuffer(fixture,0,512),"Replacement preview fixture could not be written");
            writer.reset();
            const auto takeCount=p.history().size();
            p.loadSample(1,sampleFile);
            auto& woodPreview=*static_cast<TextButton*>(ed->findChildWithID("sample-preview-1"));
            previewBlock(woodPreview,1);
            check(!glassPreview.getToggleState() && std::abs(buffer.getSample(0,0)-.25f)<2.e-7f &&
                  std::abs(buffer.getSample(1,0)+.375f)<2.e-7f,"Custom stereo preview did not replace the factory sample");
            p.processBlock(buffer,midi);
            check(p.previewingMaterial()==-1 && p.history().size()==takeCount,"Sample preview did not finish or created a Take");
            auto* previous=dynamic_cast<TextButton*>(ed->findChildWithID("previous-sample-1"));
            auto* next=dynamic_cast<TextButton*>(ed->findChildWithID("next-sample-1"));
            check(previous && next && p.selectedMaterialSlot(1)==7,"A second import must use the next free slot");
            previous->onClick();
            check(p.selectedMaterialSlot(1)==6 && p.materialLabel(1)==clipFile.getFileName(),
                  "The Previous arrow should recover the first imported sound");
            next->onClick();
            check(p.materialLabel(1)==sampleFile.getFileName(),"The Next arrow should recover the second imported sound");
            p.loadSample(1,clipFile);p.loadSample(1,sampleFile);p.loadSample(1,clipFile);
            check(p.selectedMaterialSlot(1)==9 && p.materialLabel(1)==sampleFile.getFileName(),
                  "The ten-slot rack must preserve earlier sounds when the row is full");
            MemoryBlock rackState;p.getStateInformation(rackState);
            rb::Processor recovered;
            recovered.setStateInformation(rackState.getData(),int(rackState.getSize()));
            check(recovered.selectedMaterialSlot(1)==9 && recovered.materialLabel(1)==sampleFile.getFileName(),
                  "The selected rack slot and sample should survive project restore");
            recovered.selectMaterialSlot(1,6);
            check(recovered.materialLabel(1)==clipFile.getFileName() && recovered.loadLanePreset(p.serialiseLanePreset()) &&
                  recovered.selectedMaterialSlot(1)==9,"User presets must also restore the entire selected rack");
            Timer::callPendingTimersSynchronously();
            saveImage(*ed,out.getChildFile("Fun Billiards - Sample Rack.png"),{721,474,314,280},2.f);
            static_cast<TextButton*>(ed->findChildWithID("sample-restore-1"))->onClick();
            p.selectMaterialSlot(1,6);
            check(p.materialLabel(1)=="Empty slot","Restore should remove all user samples from the material row");
            p.selectMaterialSlot(1,0);
            check(p.materialLabel(1)=="Factory 01","Restore should return factory variants to the row");
        }
        {
            rb::Processor rack;
            rack.prepareToPlay(48000.,256);
            rack.set("steplane",0);rack.set("breaktable",0);
            rack.set("sync",0);rack.set("balls",21);rack.set("coupleamt",.86f);
            check(rack.powerBreak(),"Power Break control did not launch");ready(rack);
            check(rack.get("breaktable")==1 && rack.get("angle")==0 && rack.get("power")==1,"Power Break settings wrong");
            std::shared_ptr<const rb::Clip> ref;
            constexpr const char* names[]{"01 Mix", "02 AM", "03 Ring", "04 FM"};
            for(int i=0;i<4;++i) {
                rack.set("couple",float(i));
                check(rack.fire(false,831429),"Deterministic rack shot blocked");ready(rack);
                auto take=rack.latest();
                check(take && take->file.existsAsFile() && take->take.scene.bodies.size()==22,"Rack audio capture missing");
                if(!ref) ref=take;
                else check(take->take.left!=ref->take.left && take->take.scene.hits.size()==ref->take.scene.hits.size(),"Coupling did not change sound alone");
                check(take->file.copyFileTo(out.getChildFile(String("Break - ")+names[i]+".wav")),"Break export copy failed");
                if(i==3) {
                    AudioFormatManager fm;fm.registerBasicFormats();
                    std::unique_ptr<AudioFormatReader> file(fm.createReaderFor(take->file));
                    check(file && file->bitsPerSample==24 && file->lengthInSamples==int64(take->take.left.size()),"FM take format mismatch");
                    AudioBuffer<float> stored(2,int(file->lengthInSamples));
                    check(file->read(&stored,0,stored.getNumSamples(),0,true,true),"FM take read failed");
                    for(int sample=0;sample<stored.getNumSamples();++sample)
                        check(std::abs(stored.getSample(0,sample)-take->take.left[size_t(sample)])<2e-7f,"FM wet WAV parity failed");
                    AudioBuffer<float> b(2,256); MidiBuffer midi;
                    for(int j=0;j<105;++j) rack.processBlock(b,midi);
                    auto ui=makeTestEditor(rack);
                    ui->setVisible(true);saveImage(*ui,out.getChildFile("Ricochet - Break.png"));
                    const auto takes=rack.history();
                    const Rectangle<int> waveformArea{132,655,263,90};
                    const auto thumbnails=ui->createComponentSnapshot(waveformArea,true,2.f);
                    const auto hasWaveform=[&](int y) {
                        for(int x=0;x<thumbnails.getWidth();++x) {
                            const auto pixel=thumbnails.getPixelAt(x,(y-waveformArea.getY())*2);
                            if(pixel.getGreen()>100 && pixel.getGreen()>pixel.getRed()+20 && pixel.getGreen()>pixel.getBlue()+15)
                                return true;
                        }
                        return false;
                    };
                    for(int row=0;row<3;++row) {
                        const auto& wave=takes[takes.size()-1-size_t(row)].wave;
                        check(*std::max_element(wave.begin(),wave.end())>.8f,"Expected loud Takes for the waveform check");
                        const auto top=659+29*row;
                        check(hasWaveform(top+14),"Take waveform must remain visible");
                        for(int y=top-2;y<=top+3;++y)
                            check(!hasWaveform(y),"A loud waveform entered the gutter between Take Tray rows");
                    }
                    MemoryBlock blob;rack.getStateInformation(blob);
                    rb::Processor recall;recall.setStateInformation(blob.getData(),int(blob.getSize()));
                    check(recall.get("breaktable")==1 && recall.get("balls")==21 && recall.get("couple")==3,"Break project recall failed");
                    auto legacy=recall.state.copyState();
                    for(auto* id:rb::kBreakIds) legacy.removeChild(legacy.getChildWithProperty("id",id),nullptr);
                    MemoryBlock old;AudioProcessor::copyXmlToBinary(*legacy.createXml(),old);
                    recall.setStateInformation(old.getData(),int(old.getSize()));
                    check(recall.get("breaktable")==0,"Older projects must default to fixed pads");
                }
            }
            auto& hits=ref->take.scene.hits;
            auto pairs=std::count_if(hits.begin(),hits.end(),[](const rb::Hit& h){return h.pair;});
            std::cout<<"Break demo: "<<pairs<<" pair hits, "<<hits.size()-size_t(pairs)<<" wall hits\n";
        }
        {
            rb::Processor p;Host h;p.setPlayHead(&h);p.prepareToPlay(48000.,256);
            AudioBuffer<float> block(2,256);MidiBuffer midi;p.processBlock(block,midi);
            p.set("steplane",0);
            p.set("breaktable",1);p.set("balls",21);p.set("angle",0);p.set("power",1);p.set("speed",1.55f);
            check(p.fire(false,661529),"Raw demo did not launch");ready(p);
            auto raw=p.latest();
            check(raw && raw->file.copyFileTo(out.getChildFile("Ear Candy - Raw Break.wav")),"Raw capture missing");
            p.set("fill",1);p.set("accent",1);p.set("glass",1);
            check(p.fire(false,661529,true),"Locked Fill did not render");ready(p);
            auto shaped=p.latest();
            check(shaped && shaped->take.anchor==.5 && shaped->take.audibleHits==7 &&
                shaped->take.scene.frames.size()==raw->take.scene.frames.size(),"Fill timing or geometry mismatch");
            check(shaped->file.copyFileTo(out.getChildFile("Ear Candy - Glass Suck-In.wav")),"Glass capture missing");
            h.ppq=2.90;p.processBlock(block,midi);check(p.playedSamples.load()==-2,"Fill must wait until beat 3");
            h.ppq=2.995;p.processBlock(block,midi);
            check(p.playedSamples.load()==136,"Fill did not launch at the sample for a downbeat landing");
            check(p.fire(false,901255,true),"Reroll failed");ready(p);
            auto varied=p.latest();
            check(varied->take.left!=shaped->take.left &&
                 varied->take.scene.hits.front().t==shaped->take.scene.hits.front().t,"Tone reroll mismatch");
            p.set("fill",0);p.set("accent",0);p.set("prism",1);p.set("pocket",1);p.set("sync",0);
            check(p.fire(false,661529),"Toys demo did not launch");ready(p);
            auto toys=p.latest();
            check(toys->take.scene.hasPocket && toys->take.scene.hasPrism &&
                toys->file.copyFileTo(out.getChildFile("Ear Candy - Prism and Pocket.wav")),"Toys capture missing");
            p.set("fill",1);p.set("accent",1);p.set("sync",1);
            auto ui=makeTestEditor(p);
            ui->setVisible(true);saveImage(*ui,out.getChildFile("Ricochet - Ear Candy.png"));
            MemoryBlock blob;p.getStateInformation(blob);
            rb::Processor saved;saved.setStateInformation(blob.getData(),int(blob.getSize()));
            check(saved.params().fill.enabled && saved.params().fill.prism && saved.params().fill.pocket,"Fill project recall failed");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);
            p.set("steplane",0);
            p.set("breaktable",1);p.set("balls",21);p.set("angle",0);p.set("power",1);p.set("speed",1.55f);
            p.set("sync",0);p.set("callpocket",1);p.set("fill",1);p.set("fillbeats",2);
            p.set("groove",3);p.set("groovemix",.87f);p.set("keymode",1);p.set("keyroot",2);
            p.set("couple",3);
            for(int i=0;i<3;++i) {
                p.set("target",float(i));
                p.set(rb::kBagAxes[i][0],float(rb::pocketCenter.x));p.set(rb::kBagAxes[i][1],float(rb::pocketCenter.y));
                check(p.fire(false,64120),"Called shot didn't launch");ready(p);
                auto c=p.latest();
                check(c && c->take.scene.sunk && c->take.scene.called==i && c->take.anchor==1.,
                    "Called take failed");
                check(c->file.copyFileTo(out.getChildFile(String("Called Pocket - ")+String(i+1)+" "+rb::kBagLabels[i]+".wav")),"Call WAV copy failed");
            }
            p.set("target",1);
            p.set(rb::kBagAxes[0][0],float(rb::pocketDefaults[0].x));p.set(rb::kBagAxes[0][1],float(rb::pocketDefaults[0].y));
            p.set(rb::kBagAxes[2][0],float(rb::pocketDefaults[2].x));p.set(rb::kBagAxes[2][1],float(rb::pocketDefaults[2].y));
            check(p.fire(false,64120),"Ring take didn't launch");ready(p);
            auto ui=makeTestEditor(p);
            ui->setVisible(true);saveImage(*ui,out.getChildFile("Ricochet - Play.png"));
            const auto now=Time::getCurrentTime();
            const auto a=rb::table::project({1.465,.79});
            const auto b=rb::table::project({1.332,.695});
            const auto mouse=Desktop::getInstance().getMainMouseSource();
            auto event=[&](Point<float> at,bool dragged,int mods){
                return MouseEvent(mouse,at,ModifierKeys(mods),0.f,0.f,0.f,0.f,0.f,ui.get(),ui.get(),now,a,now,1,dragged);};
            const auto count=p.history().size();
            ui->mouseDown(event(a,false,ModifierKeys::leftButtonModifier));
            ui->mouseDrag(event(b,true,ModifierKeys::leftButtonModifier));ui->mouseUp(event(b,true,0));
            check(std::abs(p.params().play.pockets[1].y-.695)<.001 && p.history().size()==count,
               "Dragging a pocket must move it without firing a shot");
            MemoryBlock blob;p.getStateInformation(blob);
            rb::Processor recall;recall.setStateInformation(blob.getData(),int(blob.getSize()));
            check(recall.params().play.key&&recall.params().play.call&&recall.params().play.groove==3 &&
              std::abs(recall.params().play.pockets[1].x-1.332)<.001,"Play settings and bag positions not recalled");
            const auto slot=rb::table::project(rb::pocketSlots[2]);
            ui->mouseDown(event(slot,false,ModifierKeys::leftButtonModifier));ui->mouseUp(event(slot,false,0));
            check(std::abs(p.params().play.pockets[1].x-rb::pocketSlots[2].x)<.001 &&
                  std::abs(p.params().play.pockets[1].y-rb::pocketSlots[2].y)<.001 && p.history().size()==count,
                  "An unused rail hole should dock the called payoff without firing");
            {
                rb::Processor pool;
                pool.set("steplane",0);
                pool.set("breaktable",1);pool.set("balls",15);pool.set("angle",0);pool.set("power",1);
                pool.set("callpocket",1);pool.set("groove",3);pool.set("fill",1);pool.set("keymode",1);
                pool.set("keyroot",2);pool.set("target",1);
                auto table=makeTestEditor(pool);
                table->setVisible(true);saveImage(*table,out.getChildFile("Ricochet - Billiard Table.png"));
            }
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);
            p.set("steplane",0);
            p.set("breaktable",1);p.set("balls",21);p.set("angle",-3);p.set("power",1);p.set("speed",1.55f);
            p.set("sync",0);p.set("bpm",128);p.set("fill",1);p.set("fillbeats",2);p.set("density",9);
            p.set("pitch",-2);p.set("volume",.30f);p.set("dark",.23f);p.set("palblend",.73f);
            std::shared_ptr<const rb::Clip> base;
            for(int i=0;i<4;++i) {
                p.set("palette",float(i));
                check(p.fire(false,511228,i!=0),"Palette take did not start");ready(p);
                auto t=p.latest();
                if(i==0) base=t;
                else check(t->take.left!=base->take.left && t->take.scene.frames.size()==base->take.scene.frames.size(),
                           "Palette recording mismatched or inactive");
                check(t->file.copyFileTo(out.getChildFile(String("Palette - ")+String(i+1)+" "+rb::paletteNames[i]+".wav")),
                      "Palette WAV copy failed");
            }
            check(p.materialLabel(0)=="Material + electronic layer","Hybrid label wrong");
            auto ed=makeTestEditor(p);
            ed->setVisible(true);saveImage(*ed,out.getChildFile("Ricochet - Sound Bank.png"));
            MemoryBlock state;p.getStateInformation(state);
            rb::Processor recalled;recalled.setStateInformation(state.getData(),int(state.getSize()));
            check(recalled.params().palette==3 && std::abs(recalled.params().paletteMix-.73)<.001,
                "Palette and layer failed project recall");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);
            p.set("steplane",0);
            p.set("breaktable",1);p.set("balls",15);p.set("angle",0);p.set("power",1);p.set("speed",1.43f);
            p.set("sync",0);p.set("bpm",128);p.set("fill",1);p.set("fillbeats",2);p.set("density",6);
            p.set("palette",3);p.set("palblend",.57f);
            p.set("chance",1);p.set("fxmix",.82f);
            for(int i=0;i<3;++i) {
                p.set("reverse",i>0?1.f:0.f);p.set("revstyle",i==2?1.f:0.f);
                check(p.fire(false,311029,i>0),"Reverse take failed");ready(p);
                auto c=p.latest();constexpr const char* nam[]{"1 Dry","2 After Hit","3 Suck-In"};
                check(c->file.copyFileTo(out.getChildFile(String("Reverse - ")+nam[i]+".wav")),"Reverse WAV export failed");
            }
            p.set("fill",0);p.set("stutter",1);p.set("crush",1);p.set("ring",1);p.set("couple",3);
            p.set("callpocket",1);p.set("target",1);
            check(p.fire(false,311102),"Impact playback shot failed");ready(p);
            auto clip=p.latest();
            check(std::count_if(clip->take.visuals.begin(),clip->take.visuals.end(),[](auto& h){return h.shape&rb::HitFM;})>0,
                "FM marker not emitted for the actual shot");
            AudioBuffer<float> b(2,256);MidiBuffer midi;
            for(int i=0;i<50;++i) p.processBlock(b,midi);
            p.set("callpocket",0);
            auto ed=makeTestEditor(p);
            ed->setVisible(true);
            for(auto* child:ed->getChildren())
                if(auto* btn=dynamic_cast<TextButton*>(child);btn&&btn->getButtonText()=="GLITCH"&&btn->onClick) btn->onClick();
            saveImage(*ed,out.getChildFile("Ricochet - Impact FX.png"));
            p.set("impactui",0);
            MemoryBlock state;p.getStateInformation(state);
            rb::Processor recalled;recalled.setStateInformation(state.getData(),int(state.getSize()));
            check(recalled.get("impactui")==0 && recalled.params().glitch.reverseLead,"Visual off or Reverse timing not recalled");
        }
        {
            rb::Processor p;Host h;p.setPlayHead(&h);p.prepareToPlay(48000.,256);
            AudioBuffer<float> b(2,256);MidiBuffer midi;p.processBlock(b,midi);
            p.set("steplane",1);p.set("lanecount",0);
            for(auto* id:rb::kLaneStepIds) p.set(id,0);
            p.set(rb::kLaneStepIds[0],2);p.set(rb::kLaneStepIds[6],rb::types+3);
            p.set(rb::kLaneStepIds[9],4);
            p.set("fill",1);p.set("breaktable",1);
            auto ed=makeTestEditor(p);ed->setVisible(true);
            const auto mouse=Desktop::getInstance().getMainMouseSource();
            const auto click=[&](int i,int mods){
                const auto now=Time::getCurrentTime();
                const auto xy=rb::table::project(rb::laneSlot(i,8));
                const auto event=MouseEvent(mouse,xy,ModifierKeys(mods),0.f,0.f,0.f,0.f,0.f,ed.get(),ed.get(),now,xy,now,1,false);
                ed->mouseDown(event);ed->mouseUp(event);
            };
            click(2,ModifierKeys::leftButtonModifier);
            check(p.get(rb::kLaneStepIds[2])==1,"Lane UI didn't place selected material");
            click(2,ModifierKeys::leftButtonModifier);
            check(p.get(rb::kLaneStepIds[2])==1,"Selecting the lane ball should not erase it");
            click(2,ModifierKeys::rightButtonModifier);
            check(p.get(rb::kLaneStepIds[2])==0 && p.history().empty(),"Erasing a step incorrectly launched");
            TextButton* play=nullptr;
            for(auto* child:ed->getChildren())
                if(auto* button=dynamic_cast<TextButton*>(child);button&&button->getButtonText()=="PLAY LANE") play=button;
            check(play && bool(play->onClick),"Step Lane launch button missing");
            play->onClick();ready(p);
            auto eight=p.latest();
            check(eight && eight->take.audibleHits==2 && eight->take.scene.hits[1].t==.75 &&
                eight->take.laneBpm==120 && eight->take.left.size()>=48000 && p.takeCount()==0,
                "Step Lane Play should prepare the loop without saving a take");
            h.ppq=.44;p.processBlock(b,midi);check(p.playedSamples.load()==-2,"Lane did not queue on next beat");
            h.ppq=.995;p.processBlock(b,midi);
            check(p.playedSamples.load()==136,"Lane missed sample-accurate quarter note");
            for(int j=0;j<120;++j) check(b.getSample(0,j)==0.f,"Playback leaked before the beat");
            for(int j=120;j<256;++j) check(b.getSample(0,j)==eight->take.left[size_t(j-120)],"First step output mismatch");
            check(p.fire(false,600),"Lane could not replay");ready(p);
            check(eight->take.left==p.latest()->take.left,"Same lane did not replay identically");
            p.set("lanecount",1);p.set("bpm",128);p.set("sync",0);p.set("palette",3);
            for(int i=0;i<16;++i) p.set(rb::kLaneStepIds[i],float(rb::LaneSettings{}.steps[size_t(i)]));
            for(int wet=0;wet<2;++wet) {
                p.set("reverse",float(wet));p.set("revstyle",1);
                p.set("stutter",float(wet));p.set("chance",1);p.set("fxmix",.61f);p.set("repeats",3);p.set("fxstep",3);
                check(p.fire(false),"16-step render failed");ready(p);
                auto full=p.latest();
                check(full->take.laneBpm==128 && full->take.audibleHits==5 && full->take.scene.hits.back().t==1.7578125,
                      "16-step tempo or event count wrong");
                check(saveLaneTake(p).file.copyFileTo(out.getChildFile(wet?"Step Lane - 128 Glitch.wav":"Step Lane - 128 Dry.wav")),
                      "Could not save Lane demo");
            }
            Thread::sleep(40);
            Timer::callPendingTimersSynchronously();
            const auto shotFile=out.getChildFile("Ricochet - Step Lane.png");
            shotFile.deleteFile();
            saveImage(*ed,shotFile);
            MemoryBlock blob;p.getStateInformation(blob);
            rb::Processor recall;recall.setStateInformation(blob.getData(),int(blob.getSize()));
            check(recall.params().lane.enabled && recall.params().lane.steps[15]==rb::types+1 &&
                recall.get("lanecount")==1 && recall.history().empty(),"Lane project recall failed");
            auto legacy=recall.state.copyState();
            for(auto* id:rb::kLaneStepIds) legacy.removeChild(legacy.getChildWithProperty("id",id),nullptr);
            for(auto* id:{"steplane","lanecount","lanediv"}) legacy.removeChild(legacy.getChildWithProperty("id",id),nullptr);
            MemoryBlock old;AudioProcessor::copyXmlToBinary(*legacy.createXml(),old);
            recall.setStateInformation(old.getData(),int(old.getSize()));
            check(!recall.params().lane.enabled && recall.get(rb::kLaneStepIds[0])==2 && recall.params().rack.enabled,
                "Migrating old state must preserve physics");
            p.set("steplane",0);
            check(p.fire(false),"Could not return to physics");ready(p);
            check(!p.latest()->take.lane.enabled && !p.latest()->take.scene.bodies.empty(),"Physics lost after switching mode");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);p.set("sync",0);
            auto ed=makeTestEditor(p);ed->setVisible(true);
            auto* grid=dynamic_cast<ComboBox*>(ed->findChildWithID("lane-count"));
            auto* division=dynamic_cast<ComboBox*>(ed->findChildWithID("lane-division"));
            check(grid && division && grid->getNumItems()==rb::maxLaneSteps &&
                  division->getNumItems()==int(rb::laneDivisions.size()),"The expanded grid menus are incomplete");
            grid->setSelectedId(12,sendNotificationSync);
            division->setSelectedId(12,sendNotificationSync); // 1/8 triplet
            check(p.params().lane.count()==12 && division->getText()=="1/8 T","The triplet grid selection failed");
            check(p.fire(false),"Could not play the triplet grid");ready(p);
            const auto triplet=p.latest();
            check(triplet && triplet->loopSamples==96000,"Twelve 1/8 triplets must loop over one 4/4 bar");
            AudioBuffer<float> audio(2,256);MidiBuffer midi;p.processBlock(audio,midi);
            division->setSelectedId(21,sendNotificationSync); // Dotted 1/16
            const auto dotted=waitForLoopEdit(p,triplet);
            check(dotted && dotted!=triplet && dotted->loopSamples==108000 && p.takeCount()==0,
                  "A live division edit should replace the loop without saving a take");
            saveImage(*ed,out.getChildFile("Fun Billiards - Expanded Grid.png"));

            MemoryBlock project;p.getStateInformation(project);
            rb::Processor recall;recall.setStateInformation(project.getData(),int(project.getSize()));
            check(recall.params().lane.count()==12 && recall.params().lane.division==20,
                  "The host project lost the extended grid");
            const auto preset=p.serialiseLanePreset();
            check(recall.loadInitLane() && recall.params().lane.count()==16 && recall.params().lane.division==1 &&
                  recall.loadLanePreset(preset) && recall.params().lane.count()==12 && recall.params().lane.division==20,
                  "Init or preset recall failed to restore grid settings");
            auto legacy=parseXML(preset);
            legacy->removeAttribute("lanesteps");legacy->removeAttribute("lanedivext");
            legacy->setAttribute("lanecount",0);legacy->setAttribute("lanediv",2);
            check(recall.loadLanePreset(legacy->toString()) && recall.params().lane.count()==8 &&
                  recall.params().lane.division==2,"Legacy presets must clear grid overrides");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);p.set("sync",0);
            p.setLaneStepCount(8);
            for(int i=0;i<16;++i) p.clearLaneSlot(i);
            p.set(rb::kLaneStepIds[1],2);p.set(rb::kLaneStepIds[2],3);
            auto ed=makeTestEditor(p);ed->setVisible(true);
            auto* rhythm=dynamic_cast<ComboBox*>(ed->findChildWithID("lane-ball-rhythm"));
            check(rhythm && rhythm->isVisible() && !rhythm->isEnabled(),"Rhythm should require selecting a ball");
            const auto selectBall=[&](int slot) {
                const auto mouse=Desktop::getInstance().getMainMouseSource();
                const auto now=Time::getCurrentTime();
                const auto xy=rb::table::project(rb::laneSlot(slot,8));
                const auto event=MouseEvent(mouse,xy,ModifierKeys(ModifierKeys::leftButtonModifier),0.f,0.f,0.f,
                                            0.f,0.f,ed.get(),ed.get(),now,xy,now,1,false);
                ed->mouseDown(event);ed->mouseUp(event);
            };
            selectBall(1);
            check(rhythm->isEnabled() && rhythm->getText()=="Single","A selected ball should start with one hit");
            check(p.fire(false),"Could not start the per-ball rhythm loop");ready(p);
            const auto single=p.latest();
            AudioBuffer<float> buffer(2,256);MidiBuffer midi;p.processBlock(buffer,midi);
            rhythm->setSelectedId(2,sendNotificationSync);
            const auto triplet=waitForLoopEdit(p,single);
            check(triplet && triplet!=single && triplet->take.scene.hits.size()==4 &&
                  triplet->loopSamples==single->loopSamples && triplet->take.left!=single->take.left &&
                  triplet->take.scene.hits[3].stepIndex==2 && triplet->take.scene.hits[3].t==.25,
                  "Setting a triplet while playing should repeat only the selected ball");
            selectBall(2);
            check(rhythm->getText()=="Single","Changing one ball must leave the next ball's rhythm alone");
            rhythm->setSelectedId(3,sendNotificationSync);
            const auto dotted=waitForLoopEdit(p,triplet);
            check(dotted && dotted!=triplet && dotted->take.scene.hits.size()==5 &&
                  dotted->take.scene.hits.back().t==.34375 && dotted->loopSamples==single->loopSamples &&
                  p.takeCount()==0,"The dotted ball should update the same loop without saving a take");
            saveImage(*ed,out.getChildFile("Fun Billiards - Per-ball Rhythm.png"));
            p.stop();
            MemoryBlock project;p.getStateInformation(project);
            rb::Processor recall;recall.setStateInformation(project.getData(),int(project.getSize()));
            const auto rhythms=p.params().lane.rhythms;
            check(recall.params().lane.rhythms==rhythms && recall.loadInitLane() &&
                  recall.params().lane.rhythms==rb::LaneSettings{}.rhythms &&
                  recall.loadLanePreset(p.serialiseLanePreset()) && recall.params().lane.rhythms==rhythms,
                  "Per-ball rhythm should round-trip in projects and presets");
            auto legacy=parseXML(p.serialiseLanePreset());
            for(const auto* id:rb::kLaneRhythmIds) legacy->removeAttribute(id);
            check(recall.loadLanePreset(legacy->toString()) && recall.params().lane.rhythms==rb::LaneSettings{}.rhythms,
                  "Older presets should default to one hit per ball");
            p.clearLaneSlot(2);
            check(p.params().lane.rhythms[2]==rb::LaneRhythm::single,"Clearing a ball should clear its rhythm");
        }
        {
            Host host;host.bpm=127.5;
            rb::Processor p;p.setPlayHead(&host);p.prepareToPlay(48000.,257);p.set("steplane",1);
            AudioBuffer<float> tempoBlock(2,257);MidiBuffer tempoMidi;p.processBlock(tempoBlock,tempoMidi);
            auto editor=makeTestEditor(p);
            auto* sync=dynamic_cast<ToggleButton*>(editor->findChildWithID("tempo-sync"));
            auto* bpm=dynamic_cast<Slider*>(editor->findChildWithID("manual-bpm"));
            auto* shotTab=editor->findChildWithID("shot-tab");
            auto* fxTab=editor->findChildWithID("lane-fx-tab");
            auto* value=bpm?dynamic_cast<Label*>(bpm->findChildWithID("slider-value-field")):nullptr;
            check(sync && bpm && value && sync->isVisible() && bpm->isVisible() &&
                  sync->getY()==bpm->getY() && sync->getRight()<bpm->getX() && bpm->getBottom()<87 &&
                  sync->getToggleState() && !bpm->isEnabled() && !value->isEditable() && value->getText()=="127.5 BPM",
                  "The header should show a locked host tempo when Sync is on");
            check(shotTab && !shotTab->isVisible() && fxTab && fxTab->isVisible(),
                  "The Step Lane sidebar should open on FX without a Tempo tab");
            const auto mouse=Desktop::getInstance().getMainMouseSource();
            const auto time=Time::getCurrentTime();
            const auto point=value->getLocalBounds().getCentre().toFloat();
            auto event=[&](Component* component,Point<float> position,int modifiers,bool drag) {
                return MouseEvent(mouse,position,ModifierKeys(modifiers),0.f,0.f,0.f,0.f,0.f,
                                  component,component,time,point,time,1,drag);
            };
            sync->setToggleState(false,sendNotificationSync);
            check(p.get("sync")==0 && bpm->isEnabled() && value->isEditableOnSingleClick() && value->getText()=="120 BPM",
                  "Turning Sync off should restore the saved manual tempo");
            bpm->showTextBox();
            auto* input=value->getCurrentTextEditor();
            check(input,"Clicking BPM must start numeric editing");
            input->setText("151",false);
            value->hideEditor(false);
            check(p.get("bpm")==151 && value->getText()=="151 BPM","Typed BPM did not update the processor");
            const auto dragTempo=[&](float dy) {
                bpm->mouseDown(event(bpm,point,ModifierKeys::leftButtonModifier,false));
                const auto end=point.translated(0.f,dy);
                bpm->mouseDrag(event(bpm,end,ModifierKeys::leftButtonModifier,true));
                bpm->mouseUp(event(bpm,end,0,true));
            };
            dragTempo(-24.f);
            check(p.get("bpm")>151,"Dragging up should raise BPM");
            const auto raised=p.get("bpm");
            dragTempo(12.f);
            const auto manual=p.get("bpm");
            check(manual<raised && manual>151,"Dragging down should lower BPM without jumping to an absolute position");
            sync->setToggleState(true,sendNotificationSync);
            host.bpm=265.5;p.processBlock(tempoBlock,tempoMidi);
            for(int i=0;i<20 && value->getText()!="265.5 BPM";++i) {
                Thread::sleep(30);Timer::callPendingTimersSynchronously();
            }
            dragTempo(-24.f);
            check(p.get("sync")==1 && !bpm->isEnabled() && !value->isEditable() && !value->getCurrentTextEditor() &&
                  p.get("bpm")==manual && value->getText()=="265.5 BPM",
                  "Sync must display the current host tempo without changing the manual setting");
            saveImage(*editor,out.getChildFile("Fun Billiards - Synced Tempo.png"));
            sync->setToggleState(false,sendNotificationSync);
            check(bpm->getValue()==manual,"Unsyncing must restore the same manual tempo");
            saveImage(*editor,out.getChildFile("Fun Billiards - Manual Tempo.png"));
            p.set("bpm",240);p.set("lanecount",0);p.set("lanediv",2);
            for(int i=0;i<16;++i) p.clearLaneSlot(i);
            p.set(rb::kLaneStepIds[7],3);p.set(rb::kLanePitchIds[7],-36);
            auto* play=dynamic_cast<TextButton*>(editor->findChildWithID("shot"));
            auto* halt=dynamic_cast<TextButton*>(editor->findChildWithID("stop"));
            auto* save=dynamic_cast<TextButton*>(editor->findChildWithID("save-take"));
            check(play && halt && save && save->isVisible(),"Step Lane transport missing");
            play->onClick();ready(p);
            const auto clip=p.latest();
            constexpr int period=12000,blockSize=257;
            check(clip && clip->loopSamples==period && clip->take.left.size()>2*period,
                  "Expected a quarter-note loop with a tail lasting into later cycles");
            const auto steady=int((clip->take.left.size()-1)/period)*period;
            const int blocks=(steady+2*period+blockSize-1)/blockSize;
            AudioBuffer<float> block(2,blockSize),played(2,blocks*blockSize);MidiBuffer midi;
            for(int i=0;i<blocks;++i) {
                p.processBlock(block,midi);
                for(int ch=0;ch<2;++ch) played.copyFrom(ch,i*blockSize,block,ch,0,blockSize);
            }
            for(int ch=0;ch<2;++ch) {
                const auto& captured=ch==0?clip->take.left:clip->take.right;
                const auto* samples=played.getReadPointer(ch);
                check(std::equal(captured.begin(),captured.begin()+period,samples),"The first loop changed the captured audio");
                check(std::equal(captured.begin()+period,captured.begin()+period+period/2,samples+period),
                      "The first repeat dropped its previous cycle's tail");
                check(std::equal(samples+steady,samples+steady+period,samples+steady+period),
                      "Steps did not repeat at the same sample positions across block boundaries");
            }
            check(played.getMagnitude(period,period/2)>.001f && p.playedSamples.load()==blocks*blockSize%period &&
                  p.takeCount()==0 && !clip->file.existsAsFile(),"Loop phase, tail or capture history was incorrect");
            p.toggleMaterialPreview(0);
            bool heardMaterial=false;
            for(int i=0;i<250 && !heardMaterial;++i) {
                const auto phase=p.playedSamples.load();
                p.processBlock(block,midi);
                check(phase>=0 && p.playedSamples.load()==(phase+blockSize)%period,"Material preview interrupted the Step Lane loop");
                for(int j=0;j<blockSize;++j)
                    heardMaterial|=std::abs(block.getSample(0,j)-played.getSample(0,steady+(phase+j)%period))>1.e-5f;
                if(!heardMaterial) Thread::sleep(4);
            }
            check(heardMaterial,"Material preview was inaudible over the Step Lane loop");
            p.toggleMaterialPreview(0);
            const auto phase=p.playedSamples.load();
            check(p.rollPattern(44173,3),"Could not roll the playing loop");ready(p);
            const auto rolled=p.latest();
            check(rolled && rolled->id!=clip->id && rolled->take.left!=clip->take.left &&
                  rolled->take.laneBpm==clip->take.laneBpm && p.playedSamples.load()==phase && p.takeCount()==0,
                  "Live roll must change the audio without resetting the phase or saving");
            p.processBlock(block,midi);
            const auto& after=rolled->loopAudio[0].empty()?rolled->take.left:rolled->loopAudio[0];
            constexpr int fadeSamples=240;
            for(int j=fadeSamples;j<blockSize;++j) {
                const auto position=size_t(phase+j);
                const auto sample=position<after.size()?position:
                    after.size()-rolled->loopSamples+(position-after.size())%rolled->loopSamples;
                check(block.getSample(0,j)==after[sample],"Rolled audio did not take over in the next block");
            }
            const auto savedPhase=p.playedSamples.load();
            save->onClick();ready(p);
            check(p.takeCount()==1 && p.history().front().sourceClip==rolled->id &&
                  p.playedSamples.load()==savedPhase && p.latest()==rolled,"Save Take changed or restarted the playing loop");
            WavAudioFormat format;
            std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(p.history().front().file.createInputStream().release(),true));
            check(reader && reader->lengthInSamples==int64(rolled->take.left.size()),"Save Take exported the wrong one-pass duration");
            AudioBuffer<float> saved(2,int(reader->lengthInSamples));
            check(reader->read(&saved,0,saved.getNumSamples(),0,true,true),"Saved loop WAV could not be decoded");
            for(int i=0;i<saved.getNumSamples();++i)
                check(std::abs(saved.getSample(0,i)-rolled->take.left[size_t(i)])<2.e-7f &&
                      std::abs(saved.getSample(1,i)-rolled->take.right[size_t(i)])<2.e-7f,
                      "Saved WAV did not match the rolled playback source");
            halt->onClick();p.processBlock(block,midi);
            check(p.playedSamples.load()==-1 && p.previewingMaterial()==-1 && block.getMagnitude(0,blockSize)==0.f,
                  "STOP did not silence the loop and material preview");
            play->onClick();ready(p);p.processBlock(block,midi);
            p.set("steplane",0);p.processBlock(block,midi);
            check(p.playedSamples.load()==-1,"Leaving Step Lane did not stop its loop");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);p.set("sync",0);p.set("steplane",1);
            p.set("lanecount",0);p.set(rb::kLaneStepIds[14],5);
            auto ed=makeTestEditor(p);ed->setVisible(true);
            TextButton* dice=nullptr;
            for(auto* child:ed->getChildren())
                if(child->getComponentID()=="roll-dice") dice=dynamic_cast<TextButton*>(child);
            check(dice && dice->getButtonText()=="ROLL PATTERN" && bool(dice->onClick),"Lane dice button missing");
            const auto before=p.params().lane;
            const auto oldPixels=dice->createComponentSnapshot(dice->getLocalBounds());
            const bool recordDice=argc>2 && std::string(argv[2])=="--dice-preview";
            const Rectangle<int> diceRegion{27,98,687,516};
            std::vector<Image> frames;
            if(recordDice) {
                frames.reserve(14);
                frames.push_back(ed->createComponentSnapshot(diceRegion));
            }
            dice->onClick();
            const auto rollStart=Time::getMillisecondCounterHiRes();
            const auto after=p.params().lane;
            check(after.tone!=0 && after.steps!=before.steps && after.steps[14]==5 &&
                p.history().empty() && !p.busy.load(),"Lane dice must swap pattern and samples without firing");
            Image moving;
            if(recordDice) {
                for(int i=0;i<13;++i) {
                    auto delay=rollStart+40.*i-Time::getMillisecondCounterHiRes();
                    if(delay>0.) Thread::sleep(int(delay));
                    if(i==3) moving=dice->createComponentSnapshot(dice->getLocalBounds());
                    frames.push_back(ed->createComponentSnapshot(diceRegion));
                }
                PNGImageFormat fmt;
                for(size_t i=0;i<frames.size();++i) {
                    auto imageFile=out.getChildFile("DiceFrame"+String(int(i)).paddedLeft('0',2)+".png");
                    imageFile.deleteFile();
                    auto stream=imageFile.createOutputStream();
                    check(stream!=nullptr && fmt.writeImageToStream(frames[i],*stream),"Could not save dice motion frame");
                }
            } else {
                Thread::sleep(130);
                moving=dice->createComponentSnapshot(dice->getLocalBounds());
            }
            int delta=0;
            for(int x=0;x<moving.getWidth();++x) for(int y=0;y<moving.getHeight();++y)
                delta+=moving.getPixelAt(x,y)!=oldPixels.getPixelAt(x,y);
            check(delta>150,"Dice animation did not change rendered pixels");
            if(!recordDice) saveImage(*ed,out.getChildFile("Ricochet - Dice Mid Roll.png"));
            Thread::sleep(400);Timer::callPendingTimersSynchronously();
            saveImage(*ed,out.getChildFile("Ricochet - Dice Step Lane.png"));
            check(p.fire(false),"Rolled pattern cannot play");ready(p);
            auto take=p.latest();
            check(take && take->take.lane.tone==after.tone && take->take.audibleHits>=2 && p.takeCount()==0,
                "Rolled lane did not play without saving");
            MemoryBlock mem;p.getStateInformation(mem);
            rb::Processor recalled;recalled.setStateInformation(mem.getData(),int(mem.getSize()));
            check(recalled.params().lane.tone==after.tone && recalled.params().lane.steps==after.steps,
                "Rolled waveform selection and pattern not recalled");
            p.set("steplane",0);p.set("breaktable",1);p.set("speed",.45f);p.set("friction",2.5f);
            for(int wait=0;wait<20 && dice->getButtonText()!="RANDOM SHOT";++wait) {
                Thread::sleep(30);Timer::callPendingTimersSynchronously();
            }
            check(dice->getButtonText()=="RANDOM SHOT","Physics dice label not switched");
            const auto count=p.history().size();
            dice->onClick();ready(p);
            check(p.history().size()==count+1 && !p.latest()->take.lane.enabled && p.latest()->file.existsAsFile(),
                "Physics dice did not automatically capture exactly one WAV");
            Thread::sleep(500);Timer::callPendingTimersSynchronously();
            saveImage(*ed,out.getChildFile("Ricochet - Dice Free Table.png"));
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);p.set("sync",0);
            check(p.loadInitLane(),"Could not initialise the FX test");
            p.set(rb::kLaneStepIds[1],1);p.set(rb::kLaneStepIds[2],2);
            p.set(rb::kLaneFxIds[2],rb::LaneRing);
            p.set("reverse",1);p.set("revstyle",1);p.set("fxmix",.85f);p.set("chance",1);
            p.set("repeats",7);p.set("ringhz",916);
            auto ed=makeTestEditor(p);ed->setVisible(true);
            auto* viewport=dynamic_cast<Viewport*>(ed->findChildWithID("fx-viewport"));
            check(viewport && viewport->getViewedComponent(),"FX viewport should contain the action buttons");
            auto* panel=viewport->getViewedComponent();
            auto* clear=dynamic_cast<TextButton*>(panel->findChildWithID("fx-clear"));
            auto* bypass=dynamic_cast<ToggleButton*>(panel->findChildWithID("fx-bypass"));
            check(clear && bypass && clear->isVisible() && bypass->isVisible() && clear->getRight()<bypass->getX(),
                  "Clear and Bypass should be separate actions in Global FX");
            check(p.fire(false),"Could not play the wet FX loop");ready(p);
            const auto wet=p.latest();
            check(wet && wet->take.scene.hits.size()==2 && wet->take.scene.hits[0].glitched &&
                  wet->take.scene.hits[1].glitched,"Expected both global and per-step FX in the wet loop");
            AudioBuffer<float> buffer(2,256);MidiBuffer midi;p.processBlock(buffer,midi);
            const auto phase=p.playedSamples.load();
            bypass->setToggleState(true,sendNotificationSync);
            const auto dry=waitForLoopEdit(p,wet);
            check(dry && dry!=wet && dry->take.left!=wet->take.left && !dry->take.scene.hits[0].glitched &&
                  !dry->take.scene.hits[1].glitched && p.params().glitch.reverse &&
                  p.params().lane.fxMask[2]==rb::LaneRing && p.playedSamples.load()==phase,
                  "Bypass should leave both FX configurations and the running phase intact");
            saveImage(*ed,out.getChildFile("Fun Billiards - FX Clear and Bypass.png"));
            const auto preset=p.serialiseLanePreset();
            MemoryBlock project;p.getStateInformation(project);
            rb::Processor recall;recall.setStateInformation(project.getData(),int(project.getSize()));
            check(recall.params().glitch.bypassed && recall.loadInitLane() && !recall.params().glitch.bypassed &&
                  recall.loadLanePreset(preset) && recall.params().glitch.bypassed,
                  "Bypass should persist independently in projects and presets");
            auto legacy=parseXML(preset);legacy->removeAttribute(rb::kLaneFxBypass);
            check(recall.loadLanePreset(legacy->toString()) && !recall.params().glitch.bypassed,
                  "Older presets should start with FX active");
            bypass->setToggleState(false,sendNotificationSync);
            const auto restored=waitForLoopEdit(p,dry);
            check(restored!=dry && restored->take.left==wet->take.left && restored->take.right==wet->take.right,
                  "Disabling Bypass should restore the exact processed loop");
            bypass->setToggleState(true,sendNotificationSync);
            clear->onClick();
            const auto fx=p.params().glitch;const rb::Glitch defaults;
            check(fx.bypassed && !fx.reverse && !fx.reverseLead && fx.repeats==defaults.repeats &&
                  fx.ringHz==defaults.ringHz && std::abs(fx.mix-defaults.mix)<1.e-5 &&
                  p.params().lane.fxMask[2]==rb::LaneRing,"Clear should reset global FX but preserve bypass and per-step FX");
            p.stop();
            for(const auto* id:{"mode-table","effects-tab","glitch-tab"}) {
                auto* button=dynamic_cast<TextButton*>(ed->findChildWithID(id));
                check(button && button->isVisible(),"Free Table Glitch should remain accessible");
                button->onClick();
            }
            check(bypass->isVisible() && !bypass->getToggleState(),"Free Table must have its own bypass state");
            bypass->setToggleState(true,sendNotificationSync);
            check(p.params().glitch.bypassed && p.resetFreeTable() && !p.params().glitch.bypassed &&
                  p.get(rb::kLaneFxBypass)==1,"Free Table reset should reset only its bypass");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);p.set("steplane",1);p.set("sync",0);
            for(int i=0;i<16;++i) p.clearLaneSlot(i);
            for(int i:{0,1,3,6,9,11,13,15}) p.set(rb::kLaneStepIds[i],1);
            auto ui=makeTestEditor(p);ui->setVisible(true);
            auto slider=[&](const char* id) -> Slider* {
                for(auto* c:ui->getChildren())
                    if(c->getComponentID()==id) return dynamic_cast<Slider*>(c);
                return nullptr;
            };
            auto* pitch=slider("lane-pitch");auto* gain=slider("lane-gain");auto* swing=slider("lane-swing");
            auto* pan=slider("lane-pan");
            auto* soundBank=dynamic_cast<ComboBox*>(ui->findChildWithID("lane-sound-bank"));
            check(pitch && gain && swing && pan && soundBank && !pitch->isEnabled() && !pan->isEnabled() &&
                  !soundBank->isEnabled(),"Step inspector missing");
            const Rectangle<int> grid{79,288,580,124};
            const auto centred=ui->createComponentSnapshot(grid);
            p.set(rb::kLanePanIds[1],-100);p.set(rb::kLanePanIds[3],100);
            const auto panned=ui->createComponentSnapshot(grid);
            const auto pixelAt=[&](const Image& image,int step,int yOffset) {
                const auto anchor=rb::table::project(rb::laneSlot(step,16));
                return image.getPixelAt(roundToInt(anchor.x)-grid.getX(),roundToInt(anchor.y)+yOffset-grid.getY());
            };
            check(pixelAt(panned,1,-20)==pixelAt(centred,1,0) && pixelAt(panned,1,0)!=pixelAt(centred,1,0) &&
                  pixelAt(panned,3,20)==pixelAt(centred,3,0) && pixelAt(panned,3,0)!=pixelAt(centred,3,0) &&
                  pixelAt(panned,0,0)==pixelAt(centred,0,0),
                  "Left Pan must move the ball up, right Pan must move it down, and center must stay on the line");
            const auto select=[&](int i,float dragY=0.f,float ballOffset=0.f) {
                const auto xy=rb::table::project(rb::laneSlot(i,16)).translated(0,ballOffset);
                const auto now=Time::getCurrentTime();
                const auto mouse=Desktop::getInstance().getMainMouseSource();
                const auto e=MouseEvent(mouse,xy,ModifierKeys(ModifierKeys::leftButtonModifier),
                    0.f,0.f,0.f,0.f,0.f,ui.get(),ui.get(),now,xy,now,1,false);
                ui->mouseDown(e);
                if(dragY!=0) {
                    const auto at=xy.translated(0,dragY);
                    const auto move=MouseEvent(mouse,at,ModifierKeys(ModifierKeys::leftButtonModifier),
                        0.f,0.f,0.f,0.f,0.f,ui.get(),ui.get(),now,xy,now,1,true);
                    ui->mouseDrag(move);ui->mouseUp(move);
                } else ui->mouseUp(e);
            };
            select(1,0.f,-20.f);
            check(pan->getValue()==-100.,"Could not select a fully left-panned ball at its visible position");
            auto* valueField=dynamic_cast<Label*>(pitch->findChildWithID("slider-value-field"));
            check(valueField && valueField->isEditable(),"Styled numeric input should remain editable");
            pitch->showTextBox();
            auto* text=valueField->getCurrentTextEditor();
            check(text && text->getJustificationType()==Justification::centred,"Numeric editor should open with centered text");
            text->setText("-1 st",false);
            pitch->hideTextBox(false);
            check(p.get(rb::kLanePitchIds[1])==-1.,"Typing into the styled field should update pitch");
            gain->setValue(-13,sendNotificationSync);
            soundBank->setSelectedId(4,sendNotificationSync);
            pan->setValue(-24,sendNotificationSync);
            select(3,0.f,20.f);
            check(pan->getValue()==100.,"Could not select a fully right-panned ball at its visible position");
            pitch->setValue(12,sendNotificationSync);gain->setValue(3,sendNotificationSync);
            check(soundBank->getText()=="Rack","Another Glass ball must keep its own bank");
            soundBank->setSelectedId(2,sendNotificationSync);
            pan->setValue(18,sendNotificationSync);
            select(9);pitch->setValue(7,sendNotificationSync);select(9,28.f);
            check(std::abs(p.get(rb::kLaneGainIds[9])+7.)<.01 && std::abs(gain->getValue()+7.)<.01,
                  "Dragging a ball did not resize its gain");
            select(3);
            check(pitch->getValue()==12. && std::abs(gain->getValue()-3.)<.01 &&
                p.get(rb::kLanePitchIds[1])==-1. && p.get(rb::kLanePitchIds[0])==0. &&
                pan->getValue()==18. && pan->getTextFromValue(18.)=="R18" && p.get(rb::kLanePanIds[1])==-24. &&
                soundBank->getText()=="Material" && p.params().lane.paletteOverrides[1]==2 &&
                p.get(rb::kLaneStepIds[1])==p.get(rb::kLaneStepIds[3]),
                "Editing or selecting a ball changed the wrong step");
            for(int sw:{50,62}) {
                swing->setValue(sw,sendNotificationSync);
                check(p.fire(false),"Swing lane did not render");ready(p);
                auto t=p.latest();
                check(t && t->take.lane.swing==sw &&
                    t->take.scene.hits[1].transpose==-1 && std::abs(t->take.scene.hits[1].gainDb+13)<.01 &&
                    t->take.scene.hits[1].pan==-24 &&
                    std::abs(t->take.scene.hits[1].t-(.125+(sw-50)*.0025))<1.e-8 &&
                    std::abs(t->take.scene.stop-2.)<1.e-8,"Pitch, gain or Swing capture mismatch");
                check(saveLaneTake(p).file.copyFileTo(out.getChildFile(sw==50?"Step Lane - Straight 50.wav":"Step Lane - Swing 62.wav")),
                    "Step timing comparison could not be written");
            }
            Thread::sleep(40);Timer::callPendingTimersSynchronously();
            check(rb::table::laneBallLabel(0).isEmpty() && rb::table::laneBallLabel(12)=="12" &&
                rb::table::laneBallLabel(-1)==String::fromUTF8("−1") &&
                rb::table::laneBallLabel(-48)==String::fromUTF8("−48"),"Billiard pitch labels incorrect");
            saveImage(*ui,out.getChildFile("Ricochet - Swing and Ball Controls.png"));
            saveImage(*ui,out.getChildFile("Ricochet - Billiard Number Close-up.png"),{78,287,174,126},3.f);
            MemoryBlock state;p.getStateInformation(state);
            rb::Processor recalled;recalled.setStateInformation(state.getData(),int(state.getSize()));
            check(recalled.params().lane.swing==62 &&
                recalled.params().lane.semitones[1]==-1 && std::abs(recalled.params().lane.gainDb[3]-3)<.01 &&
                recalled.params().lane.pan[1]==-24 && recalled.params().lane.pan[3]==18 &&
                recalled.params().lane.paletteOverrides==p.params().lane.paletteOverrides,
                "Per-ball settings not restored");
            const auto preset=p.serialiseLanePreset();
            check(recalled.loadLanePreset(preset) && recalled.params().lane.pan==p.params().lane.pan &&
                  recalled.params().lane.paletteOverrides==p.params().lane.paletteOverrides,
                  "Custom presets should preserve per-ball Pan and sound bank");
            auto legacy=parseXML(preset);
            for(auto* id:rb::kLanePanIds) legacy->removeAttribute(id);
            for(auto* id:rb::kLanePaletteIds) legacy->removeAttribute(id);
            check(recalled.loadLanePreset(legacy->toString()) && recalled.params().lane.pan==rb::LaneSettings{}.pan &&
                  recalled.params().lane.paletteOverrides==rb::LaneSettings{}.paletteOverrides,
                  "Old presets should start centered and follow the rack");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);
            p.set("steplane",1);p.set("sync",0);p.set("bpm",128);p.set("laneswing",62);
            for(int i=0;i<16;++i) p.clearLaneSlot(i);
            for(int i:{1,4,6,7,10,11,15}) p.set(rb::kLaneStepIds[i],float(1+i%rb::types));
            p.set(rb::kLanePitchIds[1],-1);p.set(rb::kLaneGainIds[1],-2);
            p.toggleLaneLock(1);p.toggleLaneLock(3);p.set("laneroll",1);
            auto before=p.params().lane;
            check(p.rollPattern(344,2),"Material roll did not change anything");
            auto rolled=p.params().lane;
            check(rolled.steps[1]==before.steps[1] && rolled.steps[3]==0 && rolled.tone==before.tone &&
                  rolled.semitones==before.semitones && rolled.gainDb==before.gainDb,"Lock or material-only contract broken");
            for(size_t i=0;i<16;++i) check(bool(rolled.steps[i])==bool(before.steps[i]),"Material roll moved a trigger");
            check(p.undoRoll() && p.params().lane.steps==before.steps && !p.canUndoRoll(),"Undo did not restore the roll");
            p.set("lanehandoff",9);p.set("exportstart",1);
            check(p.fire(false,344),"Relay launch rejected");ready(p);
            auto c=p.latest();
            const auto capture=saveLaneTake(p);
            check(c && c->take.breakScene && c->take.scene.hits.size()==4 &&
                  c->take.breakAt==.9375 && p.history().size()==1,"Relay must be in one capture with exact handoff");
            const auto relayGrid=size_t(std::llround(c->take.scene.stop*c->take.rate));
            check(relayGrid>0 && c->loopSamples>=c->take.left.size() && c->loopSamples%relayGrid==0,
                  "Relay loop must preserve the whole shot and restart on the grid");
            const auto trimmedSamples=int64(std::llround(capture.trimSeconds*c->take.rate));
            check(capture.file.existsAsFile() && capture.trimmedFile.existsAsFile() && trimmedSamples>0,
                  "Both export starts were not available for the same take");
            check(capture.file.copyFileTo(out.getChildFile("Ricochet Relay - Keep Grid Start.wav")) &&
                  capture.trimmedFile.copyFileTo(out.getChildFile("Ricochet Relay - Trim to First Sound.wav")),"Relay WAV copy failed");
            AudioFormatManager af;af.registerBasicFormats();
            std::unique_ptr<AudioFormatReader> a(af.createReaderFor(capture.file)), b(af.createReaderFor(capture.trimmedFile));
            check(a && b && a->lengthInSamples-b->lengthInSamples==trimmedSamples,"Trim frame count mismatch");
            AudioBuffer<float> keep(2,int(b->lengthInSamples)),trim(2,int(b->lengthInSamples));
            check(a->read(&keep,0,keep.getNumSamples(),trimmedSamples,true,true) &&
                  b->read(&trim,0,trim.getNumSamples(),0,true,true),"Both exports must decode");
            for(int j=0;j<trim.getNumSamples();++j) for(int ch=0;ch<2;++ch)
                check(keep.getSample(ch,j)==trim.getSample(ch,j),"Trim altered the samples it retained");
            auto ed=makeTestEditor(p);ed->setVisible(true);
            saveImage(*ed,out.getChildFile("Ricochet - Selective Roll and Relay.png"));
            const auto ball=rb::table::project(rb::laneSlot(1,16));
            const auto mouse=Desktop::getInstance().getMainMouseSource();
            const auto eventTime=Time::getCurrentTime();
            ed->mouseDown(MouseEvent(mouse,ball,ModifierKeys(ModifierKeys::leftButtonModifier),0.f,0.f,0.f,0.f,0.f,
                                     ed.get(),ed.get(),eventTime,ball,eventTime,1,false));
            AudioBuffer<float> hostBlock(2,256);MidiBuffer midi;
            for(int i=0;i<210;++i) p.processBlock(hostBlock,midi);
            auto* gridCount=ed->findChildWithID("lane-count");
            auto* breakButton=dynamic_cast<TextButton*>(ed->findChildWithID("lane-break-button"));
            check(gridCount && breakButton,"Relay controls not created");
            Thread::sleep(30);Timer::callPendingTimersSynchronously();
            check(gridCount->isVisible(),"Relay should keep the grid visible until a ball drag finishes");
            ed->mouseUp(MouseEvent(mouse,ball,ModifierKeys{},0.f,0.f,0.f,0.f,0.f,
                                   ed.get(),ed.get(),eventTime,ball,eventTime,1,false));
            for(int pass=0;pass<20 && gridCount->isVisible();++pass) {
                Thread::sleep(30);Timer::callPendingTimersSynchronously();
            }
            check(!gridCount->isVisible() && breakButton->isVisible(),
                  "The grid should clear the physical table while the Break toggle remains available");
            auto* next=ed->findChildWithID("next-preset");
            check(next && next->isVisible(),"Preset controls should remain accessible during Relay");
            saveImage(*ed,out.getChildFile("Ricochet - Relay During Break.png"));
            MemoryBlock mem;p.getStateInformation(mem);
            rb::Processor recall;recall.setStateInformation(mem.getData(),int(mem.getSize()));
            check(recall.laneLocks()==(uint16_t(1)<<1 | uint16_t(1)<<3) && recall.params().lane.handoff==9 &&
                  recall.get("exportstart")==1 && recall.get("laneroll")==1,"New session settings not recalled");
            recall.prepareToPlay(48000.,256);
            check(recall.fire(false,911),"The restored full shot could not play");ready(recall);
            const auto legacyRack=recall.latest();
            check(legacyRack && legacyRack->take.breakScene && legacyRack->loopSamples==c->loopSamples &&
                  legacyRack->take.left==c->take.left && legacyRack->take.right==c->take.right,
                  "A restored legacy Break must keep its physics display, duration and exact audio");
            recall.stop();
            p.stop();
            p.set("exportstart",0);
            auto* breakTab=dynamic_cast<TextButton*>(ed->findChildWithID("lane-break-tab"));
            auto* from=dynamic_cast<ComboBox*>(ed->findChildWithID("lane-handoff"));
            auto* through=dynamic_cast<ComboBox*>(ed->findChildWithID("lane-break-end"));
            auto* source=dynamic_cast<ComboBox*>(ed->findChildWithID("lane-break-source"));
            check(breakTab && from && through && source,"Break controls missing");
            breakTab->onClick();
            check(from->isVisible() && through->isVisible() && source->isVisible() &&
                  source->getItemText(1)=="Take 01","Break source should show the session's Take Tray");
            from->setSelectedId(5,sendNotificationSync);
            through->setSelectedId(9,sendNotificationSync);
            source->setSelectedItemIndex(1,sendNotificationSync);
            for(int i=0;i<500 && p.breakTakeSelection().first!=capture.id;++i) {
                Thread::sleep(10);Timer::callPendingTimersSynchronously();
            }
            auto* regenerate=ed->findChildWithID("lane-break-regenerate");
            check(regenerate && regenerate->isVisible() && !regenerate->isEnabled() && !p.regenerateBreakRack(),
                  "A Take source must disable the random rack regeneration action");
            check(p.breakTakeSelection().first==capture.id && p.fire(false),"Take Tray Break could not play");
            ready(p);
            const auto bounded=p.latest();
            check(bounded && bounded->take.breakUntil==.9375 && bounded->loopSamples==90000 &&
                  !bounded->take.breakScene && bounded->take.scene.hits.back().stepIndex==15,
                  "A Take Break should play within one loop and resume the ball grid at the end");
            for(int i=0;i<90;++i) p.processBlock(hostBlock,midi);
            Thread::sleep(40);Timer::callPendingTimersSynchronously();
            check(p.playedSamples.load()/48000.>=bounded->take.breakAt &&
                  p.playedSamples.load()/48000.<bounded->take.breakUntil && gridCount->isVisible(),
                  "Playing a bounded Break must keep the Step Lane grid available");
            const auto x=[&](int edge){return rb::table::project(rb::laneSlot(edge-1,16)).x;};
            const auto drag=[&](Point<float> start,Point<float> finish,int expectFrom,int expectThrough) {
                const auto now=Time::getCurrentTime();
                const auto event=[&](Point<float> at,int mods,bool dragged) {
                    return MouseEvent(mouse,at,ModifierKeys(mods),0.f,0.f,0.f,0.f,0.f,
                                      ed.get(),ed.get(),now,start,now,1,dragged);
                };
                ed->mouseDown(event(start,ModifierKeys::leftButtonModifier,false));
                ed->mouseDrag(event(finish,ModifierKeys::leftButtonModifier,true));
                check(from->getSelectedId()==expectFrom+1 && through->getSelectedId()==expectThrough+1,
                      "Break range menus should update during a drag");
                ed->mouseUp(event(finish,0,true));
            };
            drag({(x(4)+x(9))*.5f,299.f},{(x(6)+x(11))*.5f,299.f},6,10);
            drag({x(6),299.f},{x(5),299.f},5,10);
            drag({x(11),299.f},{x(9),299.f},5,8);
            auto* in=dynamic_cast<Slider*>(ed->findChildWithID("lane-break-in"));
            auto* outPoint=dynamic_cast<Slider*>(ed->findChildWithID("lane-break-out"));
            auto* speed=dynamic_cast<Slider*>(ed->findChildWithID("lane-break-speed"));
            auto* reverse=dynamic_cast<ToggleButton*>(ed->findChildWithID("lane-break-reverse"));
            auto* dice=dynamic_cast<TextButton*>(ed->findChildWithID("lane-break-dice"));
            check(in && outPoint && speed && reverse && dice,"Missing Break source editing controls");
            const auto wave=[&](float percent){return Point<float>{742.f+274.f*percent*.01f,333.f};};
            drag(wave(0),wave(25),5,8);
            check(in->getValue()==25. && outPoint->getValue()==100.,"Dragging the In handle must trim the source");
            outPoint->setValue(80.,sendNotificationSync);
            const auto slicePhase=p.playedSamples.load();
            drag(wave(52),wave(62),5,8);
            check(in->getValue()==35. && outPoint->getValue()==90.,"Dragging inside the source slice must move both ends");
            const auto shifted=waitForLoopEdit(p,bounded);
            check(shifted && shifted!=bounded && shifted->take.lane.breakPlayback.in==35 &&
                  shifted->take.lane.breakPlayback.out==90 && p.playedSamples.load()==slicePhase,
                  "The moved source slice should update the loop at its current beat");
            drag(wave(62),wave(95),5,8);
            check(in->getValue()==45. && outPoint->getValue()==100.,"Dragging to the right boundary must preserve slice length");
            drag(wave(72),wave(10),5,8);
            check(in->getValue()==0. && outPoint->getValue()==55.,"Dragging to the left boundary must preserve slice length");
            drag(wave(55),wave(80),5,8);
            check(in->getValue()==0. && outPoint->getValue()==80.,"Dragging the Out handle must trim only the end");
            drag(wave(0),wave(25),5,8);
            speed->setValue(3.15,sendNotificationSync);
            reverse->setToggleState(true,dontSendNotification);reverse->onClick();
            const auto sliced=waitForLoopEdit(p,shifted);
            check(sliced && sliced!=shifted && sliced->take.left!=shifted->take.left &&
                  sliced->take.lane.breakPlayback.in==25 && sliced->take.lane.breakPlayback.reverse,
                  "Break source edits must reach the running loop");
            auto* gain=dynamic_cast<Slider*>(ed->findChildWithID("lane-gain"));
            auto* pan=dynamic_cast<Slider*>(ed->findChildWithID("lane-pan"));
            auto* pitch=ed->findChildWithID("lane-pitch");
            auto* bank=ed->findChildWithID("lane-sound-bank");
            check(gain && pan && pitch && bank,"Missing shared mix controls");
            const auto click=[&](Point<float> at) {
                const auto now=Time::getCurrentTime();
                ed->mouseDown(MouseEvent(mouse,at,ModifierKeys(ModifierKeys::leftButtonModifier),
                    0.f,0.f,0.f,0.f,0.f,ed.get(),ed.get(),now,at,now,1,false));
                ed->mouseUp(MouseEvent(mouse,at,ModifierKeys{},0.f,0.f,0.f,0.f,0.f,ed.get(),ed.get(),now,at,now,1,false));
            };
            const auto ballGain=p.params().lane.effectiveGain(1);
            click(rb::table::project(rb::laneSlot(1,16)));
            check(pitch->isVisible() && bank->isVisible() && std::abs(gain->getValue()-ballGain)<1.e-4,
                  "Clicking a ball must focus its mixer and ball controls");
            auto* fxTab=dynamic_cast<TextButton*>(ed->findChildWithID("lane-fx-tab"));
            check(fxTab,"Missing FX tab");
            fxTab->onClick();
            check(!from->isVisible(),"FX should hide the Break controls");
            const Point<float> breakGrip{(x(5)+x(9))*.5f,299.f};
            click(breakGrip);
            check(breakTab->getToggleState() && from->isVisible() && p.params().lane.playsBreak() &&
                  p.params().lane.handoff==5 && p.params().lane.breakEnd==8 &&
                  !pitch->isVisible() && !bank->isVisible() && gain->isEnabled() && pan->isEnabled() &&
                  std::abs(gain->getValue())<1.e-4 && pan->getValue()==0.,
                  "Clicking an enabled Break should select it and open its controls without changing playback");
            const auto mixPhase=p.playedSamples.load();
            gain->setValue(-9.,sendNotificationSync);pan->setValue(65.,sendNotificationSync);
            const auto edited=waitForLoopEdit(p,sliced);
            check(edited && edited!=sliced && edited->take.right!=sliced->take.right &&
                  edited->take.lane.breakPan==65 && std::abs(edited->take.lane.breakGainDb+9.)<1.e-4 &&
                  p.params().lane.effectiveGain(1)==ballGain && p.playedSamples.load()==mixPhase,
                  "Break mixing should affect its audio at the current beat while keeping ball values");
            auto* audition=dynamic_cast<TextButton*>(ed->findChildWithID("lane-break-preview"));
            check(audition && audition->isVisible() && audition->isEnabled(),"The Take source should have a preview icon");
            const auto takeAudio=p.breakTakeAudio();
            const auto expected=rb::renderBreakPreview(p.params().lane,128.,48000.,takeAudio.get(),nullptr);
            const auto blockSize=size_t(hostBlock.getNumSamples());
            size_t heardAt=0;
            while(heardAt+blockSize<expected.left.size() &&
                  std::all_of(expected.left.begin()+heardAt,expected.left.begin()+heardAt+blockSize,
                              [](float s){return s==0.f;})) heardAt+=blockSize;
            check(heardAt+blockSize<=expected.left.size(),"Break audition fixture should have audible stereo data");
            audition->onClick();
            check(audition->getToggleState() && p.previewingBreak(),"The Break audition should show its stop icon");
            bool matched=false;
            for(int i=0;i<250 && !matched;++i) {
                p.processBlock(hostBlock,midi);
                matched=std::equal(expected.left.begin()+heardAt,expected.left.begin()+heardAt+blockSize,
                                   hostBlock.getReadPointer(0)) &&
                        std::equal(expected.right.begin()+heardAt,expected.right.begin()+heardAt+blockSize,
                                   hostBlock.getReadPointer(1));
                if(!matched) Thread::sleep(4);
            }
            check(matched && p.latest()==edited && p.playedSamples.load()!=mixPhase,
                  "Break preview must use the processed stereo slice while the lane continues in the background");
            const auto original=p.params().lane;
            drag(wave(52),wave(42),5,8);
            speed->setValue(1.6,sendNotificationSync);
            reverse->setToggleState(false,dontSendNotification);reverse->onClick();
            gain->setValue(-16.,sendNotificationSync);pan->setValue(-100.,sendNotificationSync);
            const auto changed=rb::renderBreakPreview(p.params().lane,128.,48000.,takeAudio.get(),nullptr);
            const auto previousCursor=heardAt+blockSize;
            const auto newCursor=expected.left.size()==changed.left.size()?previousCursor:
                size_t(double(previousCursor)*double(changed.left.size())/double(expected.left.size()));
            constexpr size_t fade=144; // 3 ms at this fixture's host rate.
            check(newCursor+blockSize<=changed.left.size() && blockSize>fade,
                  "The fixture should leave enough room to audition live edits");
            p.processBlock(hostBlock,midi);
            check(p.previewingBreak() && audition->getToggleState() && p.latest()==edited &&
                  std::equal(changed.left.begin()+newCursor+fade,changed.left.begin()+newCursor+blockSize,
                             hostBlock.getReadPointer(0)+fade) &&
                  std::equal(changed.right.begin()+newCursor+fade,changed.right.begin()+newCursor+blockSize,
                             hostBlock.getReadPointer(1)+fade),
                  "The next audio block must hear slice, speed, reverse, gain and pan edits without replaying the audition");
            p.set(rb::kBreakIn,float(original.breakPlayback.in));
            p.set(rb::kBreakOut,float(original.breakPlayback.out));
            p.set(rb::kBreakSpeed,float(original.breakPlayback.speed));
            p.set(rb::kBreakReverse,original.breakPlayback.reverse?1.f:0.f);
            p.set(rb::kBreakGain,float(original.breakGainDb));p.set(rb::kBreakPan,float(original.breakPan));
            audition->onClick();
            check(!p.previewingBreak() && !audition->getToggleState(),"Clicking the Break audition again should stop it");
            const auto phase=p.playedSamples.load();
            breakButton->onClick();
            const auto muted=waitForLoopEdit(p,edited);
            check(breakButton->getButtonText()=="BREAK MUTED" && !breakButton->getToggleState() &&
                  from->isVisible() && from->getSelectedId()==6 && through->getSelectedId()==9 && in->isEnabled() &&
                  muted && muted!=edited && muted->take.breakAt<0. && muted->take.lane.breakMuted &&
                  muted->take.scene.hits.size()>edited->take.scene.hits.size() &&
                  p.playedSamples.load()==phase && p.breakTakeSelection().first==capture.id,
                  "The left button should mute Break while preserving the range, the source and the live loop phase");
            p.getStateInformation(mem);recall.setStateInformation(mem.getData(),int(mem.getSize()));
            check(recall.params().lane.breakMuted && recall.loadLanePreset(p.serialiseLanePreset()) &&
                  recall.params().lane.breakMuted && recall.params().lane.handoff==5,
                  "A muted Break should retain its configured range in projects and presets");
            breakTab->onClick();
            check(p.params().lane.breakMuted,"Opening the right Break tab should preserve the mute state");
            fxTab->onClick();
            click(breakGrip);
            check(breakTab->getToggleState() && from->isVisible() && p.params().lane.breakMuted &&
                  breakButton->getButtonText()=="BREAK MUTED",
                  "Clicking a muted Break range should open its controls and keep it muted");
            breakButton->onClick();
            const auto resumed=waitForLoopEdit(p,muted);
            check(breakButton->getToggleState() && resumed && resumed!=muted &&
                  resumed->take.left==edited->take.left && resumed->take.right==edited->take.right &&
                  p.playedSamples.load()==phase,"Clicking again should restore the edited Break in place");
            saveImage(*ed,out.getChildFile("Fun Billiards - Break Window.png"));
            const auto preset=p.serialiseLanePreset();
            p.getStateInformation(mem);recall.setStateInformation(mem.getData(),int(mem.getSize()));
            recall.prepareToPlay(48000.,256);
            check(recall.history().empty() && recall.breakTakeSelection().second=="Take 01" && recall.fire(false),
                  "The project must embed the Break Take independently of the Take Tray");
            ready(recall);
            check(recall.latest()->take.left==edited->take.left && recall.latest()->take.right==edited->take.right,
                  "Restoring the embedded Break Take and edits changed its sound");
            check(recall.loadLanePreset(preset) && recall.params().lane.breakEnd==8 &&
                  recall.params().lane.handoff==5 && recall.params().lane.breakPlayback.out==80 &&
                  std::abs(recall.params().lane.breakPlayback.speed-3.15)<1.e-4 &&
                  recall.params().lane.breakPlayback.reverse && recall.breakTakeSelection().second=="Take 01" &&
                  recall.params().lane.breakPan==65 && std::abs(recall.params().lane.breakGainDb+9.)<1.e-4,
                  "The user preset must embed the Break source, interval and editing controls");
            dice->onClick();
            const auto rolledBreak=p.params().lane;
            check(rolledBreak.handoff==5 && rolledBreak.breakEnd==8 && p.breakTakeSelection().first==capture.id &&
                  rolledBreak.breakPlayback.in<rolledBreak.breakPlayback.out && rolledBreak.breakPlayback.speed<=2.,
                  "Break dice must randomize a valid source slice while keeping its grid placement and source");
            auto* shiftRight=dynamic_cast<TextButton*>(ed->findChildWithID("shift-lane-right"));
            auto* shiftLeft=dynamic_cast<TextButton*>(ed->findChildWithID("shift-lane-left"));
            check(shiftRight && shiftLeft && shiftRight->isVisible() && shiftLeft->isVisible(),"Step Lane shift buttons missing");
            p.set("lanehandoff",15);p.set("lanebreakend",16);
            p.set(rb::kLaneStepIds[15],3);p.set(rb::kLanePitchIds[15],6);p.set(rb::kLaneGainIds[15],-6);
            p.set(rb::kLanePanIds[15],25);p.set(rb::kLanePaletteIds[15],3);
            p.set(rb::kLaneFxIds[15],rb::LaneReverse);p.set(rb::kLaneMixIds[15],45);p.set(rb::kLaneReverseIds[15],1);
            p.set("drumsenabled",1);p.set(rb::kDrumIds[0],33025);p.set(rb::kDrumIds[2],17);
            p.set("lanelocks",32768);
            const auto rotatePhase=p.playedSamples.load();
            const auto beforeRotate=p.params().lane;
            shiftRight->onClick();
            const auto rotated=p.params().lane;
            check(rotated.steps[0]==3 && rotated.semitones[0]==6 && std::abs(rotated.gainDb[0]+6.)<1.e-4 &&
                  rotated.pan[0]==25 && rotated.paletteOverrides[0]==2 && rotated.fxMask[0]==rb::LaneReverse &&
                  rotated.fxMix[0]==45 && rotated.fxReverse[0]==1 && p.laneLocks()==1 &&
                  rotated.handoff==16 && rotated.breakEnd==1 && from->getSelectedId()==17 &&
                  through->getSelectedId()==2 && rotated.drumMasks==beforeRotate.drumMasks &&
                  p.breakTakeSelection().first==capture.id,
                  "Shifting right must move Step 16 to Step 01, wrap Break and keep the drum grid independent");
            const auto rotatedLoop=waitForLoopEdit(p,resumed);
            check(rotatedLoop && rotatedLoop!=resumed && rotatedLoop->loopSamples==90000 &&
                  rotatedLoop->take.breakUntil>rotatedLoop->take.scene.stop &&
                  rotatedLoop->take.lane.drumMasks==beforeRotate.drumMasks && p.playedSamples.load()==rotatePhase,
                  "Live rotation must keep its transport phase and the original drum triggers");
            saveImage(*ed,out.getChildFile("Fun Billiards - Wrapped Break.png"));
            shiftLeft->onClick();
            const auto unshifted=p.params().lane;
            check(unshifted.steps==beforeRotate.steps && unshifted.fxMask==beforeRotate.fxMask &&
                  unshifted.handoff==15 && unshifted.breakEnd==16 && p.laneLocks()==32768 &&
                  unshifted.drumMasks==beforeRotate.drumMasks,"Shifting left must reverse the rotation");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);
            p.set("steplane",1);p.set("sync",0);p.set("bpm",128);
            for(int i=0;i<16;++i) p.clearLaneSlot(i);
            p.set("lanehandoff",4);p.set("lanebreakend",12);
            check(p.fire(false,317),"Could not generate a random rack");ready(p);
            const auto generated=p.latest();
            check(generated && !generated->take.left.empty() && generated->take.breakWave.seconds>0.,
                  "The first play should generate audible Break audio");
            p.stop();
            p.set("speed",2.5f);p.set("palette",2);
            check(p.fire(false,1281),"Could not replay the random rack");ready(p);
            const auto replay=p.latest();
            check(replay && replay!=generated && replay->take.left==generated->take.left &&
                  replay->take.right==generated->take.right,"Play must reuse the rendered Break across stop and restart");
            const auto preset=p.serialiseLanePreset();
            const auto xml=parseXML(preset);
            check(xml && xml->getChildByName("BREAK_RACK") && !xml->getChildByName("BREAK_TAKE"),
                  "Saving a preset should embed the random rack as its own source");
            rb::Processor restored;restored.prepareToPlay(48000.,256);
            restored.set("steplane",1);restored.set("sync",0);restored.set("bpm",128);
            check(restored.loadLanePreset(preset) &&
                  restored.breakRackWave(true).peaks==generated->take.breakWave.peaks,
                  "The saved rack waveform should appear before playing the preset");
            check(restored.fire(false,892),"Saved rack preset could not play");
            ready(restored);
            const auto fromPreset=restored.latest();
            check(fromPreset && fromPreset->take.left==generated->take.left &&
                  fromPreset->take.right==generated->take.right,"The saved preset must reproduce the exact Break audio");
            p.stop();p.clearGeneratedBreak();
            check(p.fire(false,1281),"A cleared rack should regenerate");ready(p);
            check(p.latest()->take.left!=generated->take.left,"A missing rack should generate a new Break");
            p.stop();
            p.set(rb::kBreakIn,6);p.set(rb::kBreakOut,89);p.set(rb::kBreakSpeed,1.25f);
            p.set(rb::kBreakGain,-7.f);p.set(rb::kBreakPan,35);
            const auto settings=[&] {
                auto state=parseXML(p.serialiseLanePreset());
                state->deleteAllChildElementsWithTagName("BREAK_RACK");
                return state->toString();
            };
            const auto beforeSettings=settings();
            auto ed=makeTestEditor(p);ed->setVisible(true);
            auto* breakTab=dynamic_cast<TextButton*>(ed->findChildWithID("lane-break-tab"));
            auto* regenerate=dynamic_cast<TextButton*>(ed->findChildWithID("lane-break-regenerate"));
            check(breakTab && regenerate,"Missing random rack regeneration control");
            breakTab->onClick();
            const auto oldRack=p.breakRackWave(true);
            const auto idleClip=p.latest();
            check(regenerate->isVisible() && regenerate->isEnabled() && regenerate->getButtonText().isEmpty(),
                  "The Random rack source should show the regeneration icon");
            regenerate->onClick();ready(p);
            const auto newRack=p.breakRackWave(true);
            check(newRack.seconds>0. && newRack.peaks!=oldRack.peaks && settings()==beforeSettings &&
                  p.latest()==idleClip && p.playedSamples.load()==-1,
                  "Regenerating while stopped should replace only the rack source without starting playback");
            check(p.fire(false),"Could not play the regenerated rack");ready(p);
            const auto playing=p.latest();
            AudioBuffer<float> buffer(2,256);MidiBuffer midi;
            for(int i=0;i<40;++i) p.processBlock(buffer,midi);
            const auto phase=p.playedSamples.load();
            check(phase>0,"The regenerated loop should be playing");
            check(playing->take.breakWave.peaks==newRack.peaks,"Play should reuse the regenerated rack");
            for(int i=0;i<20 && !regenerate->isEnabled();++i) {
                Thread::sleep(30);Timer::callPendingTimersSynchronously();
            }
            check(regenerate->isEnabled(),"The regeneration icon should become available after rendering");
            regenerate->onClick();ready(p);
            const auto refreshed=waitForLoopEdit(p,playing);
            check(refreshed && refreshed!=playing && refreshed->take.breakWave.peaks!=newRack.peaks &&
                  settings()==beforeSettings && p.playedSamples.load()==phase,
                  "Live regeneration should replace the rack audio at the current loop phase and preserve its settings");
            restored.stop();
            check(restored.loadLanePreset(p.serialiseLanePreset()) &&
                  restored.breakRackWave(true).peaks==refreshed->take.breakWave.peaks,
                  "Saving after regeneration should embed the new rack");
            p.stop();p.processBlock(buffer,midi);p.clearGeneratedBreak();
            auto* audition=dynamic_cast<TextButton*>(ed->findChildWithID("lane-break-preview"));
            check(audition && audition->isEnabled() && p.breakRackWave(true).seconds==0.,
                  "An empty Random rack should be available to audition");
            audition->onClick();
            for(int i=0;i<250;++i) {
                p.processBlock(buffer,midi);
                if(buffer.getMagnitude(0,256)>0.f) break;
                Thread::sleep(4);
            }
            check(buffer.getMagnitude(0,256)>0.f && p.playedSamples.load()==-1 &&
                  p.breakRackWave(true).seconds>0.,"Audition should generate a missing rack without starting the Step Lane");
            audition->onClick();
        }
        {
            Host host;
            rb::Processor p;p.setPlayHead(&host);p.prepareToPlay(48000.,256);p.set("steplane",1);p.set("sync",0);p.set("laneroll",1);
            check(p.fire(false),"Could not start the loop for the drag redraw check");ready(p);
            AudioBuffer<float> buffer(2,256);MidiBuffer midi;
            for(int i=0;i<60;++i) p.processBlock(buffer,midi);
            auto ed=makeTestEditor(p);
            ed->setVisible(true);
            const auto started=p.latest();
            const auto phase=p.playedSamples.load();
            const auto playhead=rb::table::project(rb::at(started->take.scene,double(phase)/started->take.rate));
            const Rectangle<int> region{roundToInt(playhead.x)-2,282,5,7};
            const auto before=ed->createComponentSnapshot(region);
            check(before.getPixelAt(2,3)!=before.getPixelAt(0,3),"The redraw fixture must start with a visible playhead");
            const auto ball=rb::table::project(rb::laneSlot(0,16));
            const auto mouse=Desktop::getInstance().getMainMouseSource();
            const auto eventTime=Time::getCurrentTime();
            const auto event=[&](Point<float> point,int modifiers,bool drag) {
                return MouseEvent(mouse,point,ModifierKeys(modifiers),0.f,0.f,0.f,0.f,0.f,
                                  ed.get(),ed.get(),eventTime,ball,eventTime,1,drag);
            };
            ed->mouseDown(event(ball,ModifierKeys::leftButtonModifier,false));
            ed->mouseDrag(event(ball.translated(0.f,12.f),ModifierKeys::leftButtonModifier,true));
            // Publish new loop audio between UI frames while the drag is still active.
            check(p.rollPattern(46821,3),"Could not replace the active loop");ready(p);
            const auto replacement=p.latest();
            check(replacement!=started && p.audibleClip.load()==replacement->id && p.playedSamples.load()==phase,
                  "The redraw check needs a new audio clip at the same phase");
            const auto after=ed->createComponentSnapshot(region);
            check(after.getPixelAt(2,3)==before.getPixelAt(2,3),"Publishing new loop audio made the playhead disappear");
            const auto lower=ball.translated(0.f,28.f);
            ed->mouseDrag(event(lower,ModifierKeys::leftButtonModifier,true));
            const auto refreshed=waitForLoopEdit(p,replacement);
            auto* save=ed->findChildWithID("save-take");
            check(refreshed!=replacement && std::abs(refreshed->take.lane.gainDb[0]+7.)<1.e-4 &&
                  p.playedSamples.load()==phase && !p.busy.load() && save && save->isEnabled(),
                  "Live gain refresh should preserve the drag and keep the transport controls available");
            ed->mouseUp(event(lower,0,true));
            p.set("sync",1);
            const auto synced=waitForLoopEdit(p,refreshed);
            check(synced && synced!=refreshed && synced->sync && synced->take.laneBpm==120 &&
                  p.playedSamples.load()==phase,"Turning on sync should adopt the host tempo without re-queuing playback");
            p.set("sync",0);p.set("bpm",180);
            const auto manual=waitForLoopEdit(p,synced);
            const auto retimedPhase=int(double(phase)*(120./180.));
            check(manual && manual!=synced && !manual->sync && manual->take.laneBpm==180 &&
                  manual->loopSamples<synced->loopSamples && p.playedSamples.load()==retimedPhase &&
                  p.takeCount()==0,"Manual BPM must update the audible loop and keep its beat position");
            p.processBlock(buffer,midi);
            const auto& samples=manual->loopAudio[0].empty()?manual->take.left:manual->loopAudio[0];
            for(int i=240;i<buffer.getNumSamples();++i)
                check(buffer.getSample(0,i)==samples[size_t(retimedPhase+i)],"The new tempo was not used in audio output");
        }
        {
            rb::Processor p;Host host;p.setPlayHead(&host);p.prepareToPlay(48000.,256);
            p.set("steplane",1);p.set("sync",1);
            for(int slot=0;slot<16;++slot) p.clearLaneSlot(slot);
            for(int take=1;take<=4;++take) {
                p.set(rb::kLaneStepIds[1],float(take));
                saveLaneTake(p);
            }
            const auto last=p.latest();
            check(!last && p.playedSamples.load()==-1,"Saving while stopped must not start playback");
            const auto captures=p.history();
            check(captures.size()==4 && captures.front().trimSeconds>0.,"Preview fixtures need a trimmed take on the older page");
            p.set("exportstart",1);
            auto editor=makeTestEditor(p);
            TextButton* preview=nullptr;
            TextButton* older=nullptr;
            for(auto* child:editor->getChildren()) {
                if(child->getComponentID()=="take-preview-0") preview=dynamic_cast<TextButton*>(child);
                if(child->getTitle()=="Older takes") older=dynamic_cast<TextButton*>(child);
            }
            check(preview && older && preview->getButtonText().isEmpty() && preview->getTitle()=="Preview take 4" && older->isEnabled(),
                  "Take Tray preview icon or accessible title missing");
            saveImage(*editor,out.getChildFile("Fun Billiards - Take Tray.png"),{27,625,687,126},2.f);
            older->onClick();
            check(preview->getTitle()=="Preview take 1","Older page did not expose the right preview");
            AudioFormatManager formats;formats.registerBasicFormats();
            std::unique_ptr<AudioFormatReader> wav(formats.createReaderFor(captures.front().trimmedFile));
            AudioBuffer<float> expected(2,256),buffer(2,256);MidiBuffer midi;
            check(wav && wav->read(&expected,0,256,0,true,true) && expected.getMagnitude(0,256)>0.f,
                  "The trimmed export should start with the fixture's attack");
            auto startPreview=[&] {
                preview->onClick();
                check(preview->getToggleState() && preview->getTitle()=="Stop preview of take 1" && p.previewingTake()==1,
                      "Preview icon did not show its active take");
                for(int tries=0;tries<500;++tries) {
                    p.processBlock(buffer,midi);
                    if(p.takePreviewPosition()>0) break;
                    Thread::sleep(2);
                }
                check(p.takePreviewPosition()==256 && p.playedSamples.load()==-1,
                      "Take preview must start immediately off-grid without moving the stopped lane");
                for(int channel=0;channel<2;++channel)
                    check(std::equal(expected.getReadPointer(channel),expected.getReadPointer(channel)+256,buffer.getReadPointer(channel)),
                          "Take preview did not play the selected stereo WAV");
            };
            startPreview();
            saveImage(*editor,out.getChildFile("Fun Billiards - Take Tray Playing.png"),{27,625,687,126},2.f);
            preview->onClick();p.processBlock(buffer,midi);
            check(!preview->getToggleState() && preview->getTitle()=="Preview take 1" && p.previewingTake()==0 && buffer.getMagnitude(0,256)==0.,
                  "Clicking the preview again did not stop playback");
            startPreview();
            for(int64 frame=256;frame<=wav->lengthInSamples;frame+=256) p.processBlock(buffer,midi);
            check(p.previewingTake()==0 && p.playedSamples.load()==-1,"Take preview did not reset at the end");
            preview->onClick();p.stop();
            p.set("exportstart",0);
            wav.reset(formats.createReaderFor(captures.front().file));
            check(wav && wav->read(&expected,0,256,0,true,true) && expected.getMagnitude(0,256)==0.f,
                  "The grid-start export should keep the fixture's leading silence");
            startPreview();
            p.stop();p.processBlock(buffer,midi);
            check(p.previewingTake()==0 && buffer.getMagnitude(0,256)==0. && p.latest()==last && p.history().size()==captures.size(),
                  "Stopping the preview changed production playback or capture history");
        }
        {
            const auto makeFixture=[&](const char* name,int channels,int rate,int frames) {
                const auto file=out.getNonexistentChildFile(name,".wav");
                auto stream=file.createOutputStream();
                WavAudioFormat format;
                std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),rate,unsigned(channels),24,{},0));
                check(writer!=nullptr,"Custom sample fixture writer");stream.release();
                AudioBuffer<float> audio(channels,frames);
                for(int channel=0;channel<channels;++channel)
                    for(int i=0;i<frames;++i)
                        audio.setSample(channel,i,.26f*std::sin(float(i)*(.074f+.053f*channel)));
                check(writer->writeFromAudioSampleBuffer(audio,0,frames),"Custom sample fixture data");
                return file;
            };
            const auto glass=makeFixture("Custom glass fixture",1,48000,3200);
            const auto kick=makeFixture("Custom kick stereo fixture",2,44100,32768);
            const auto presetFile=out.getNonexistentChildFile("Portable kit",".fbpreset");
            MemoryBlock saved;
            std::vector<float> left,right;
            {
                struct SampleChanges final:AudioProcessorListener {
                    int count=0;
                    void audioProcessorParameterChanged(AudioProcessor*,int,float) override {}
                    void audioProcessorChanged(AudioProcessor*,const ChangeDetails& details) override {
                        if(details.nonParameterStateChanged) ++count;
                    }
                } changes;
                rb::Processor p;p.prepareToPlay(48000.,256);p.set("sync",0);p.set("drumsenabled",1);
                p.addListener(&changes);
                for(int i=0;i<16;++i) p.clearLaneSlot(i);
                p.set(rb::kLaneStepIds[1],1);p.set(rb::kDrumIds[0],4);
                auto ed=makeTestEditor(p);ed->setVisible(true);
                auto* files=dynamic_cast<FileDragAndDropTarget*>(ed.get());
                auto* text=dynamic_cast<TextDragAndDropTarget*>(ed.get());
                auto* restore=dynamic_cast<TextButton*>(ed->findChildWithID("sample-restore-drum-1"));
                auto* load=ed->findChildWithID("sample-load-drum-0");
                auto* preview=dynamic_cast<TextButton*>(ed->findChildWithID("sample-preview-drum-0"));
                check(files && text && restore && load && preview && load->isVisible(),"Drum sample controls not available");
                files->filesDropped({glass.getFullPathName()},780,529);
                check(p.materialLabel(0)==glass.getFileName() && p.materialLabel(1)=="6 factory material hits",
                      "A drop on Glass must only replace Glass");
                auto legacy=p.state.copyState();
                legacy.setProperty("sample0",glass.getFullPathName(),nullptr);
                MemoryBlock old;AudioProcessor::copyXmlToBinary(*legacy.createXml(),old);
                rb::Processor migration;migration.setStateInformation(old.getData(),int(old.getSize()));
                check(migration.materialLabel(0)==glass.getFileName(),"A legacy project must still read its stored sample path");
                check(p.fire(false),"Factory drum fixture could not play");ready(p);
                const auto factory=p.latest();
                files->filesDropped({kick.getFullPathName()},215,274);
                const auto path=URL(kick).toString(false);
                check(text->isInterestedInTextDrag(path),"A local audio file URL should be accepted as a drag");
                text->textDropped(path,759,318);
                check(p.drumSampleLabel(0)==kick.getFileName() && p.drumSampleLabel(1)==kick.getFileName() &&
                      p.drumSampleLabel(2)=="Factory kit","Each drum drop must load its targeted lane");
                restore->onClick();
                check(p.drumSampleLabel(1)=="Factory kit" && p.drumSampleLabel(0)==kick.getFileName(),
                      "Restoring one drum should keep the other samples assigned");
                check(changes.count==4,"Import and restore must tell the host that sample state changed");
                p.removeListener(&changes);
                preview->onClick();
                check(p.previewingDrum()==0,"Selected drum sample did not start previewing");
                preview->onClick();
                check(p.previewingDrum()==-1,"Drum sample preview did not stop");
                check(p.fire(false),"Custom material and drum loop could not play");ready(p);
                const auto custom=p.latest();
                check(custom && custom->take.drumHits==1 && custom->take.left!=factory->take.left &&
                      custom->take.left!=custom->take.right,"Custom stereo drum should replace the factory kick");
                left=custom->take.left;right=custom->take.right;
                p.getStateInformation(saved);
                const auto preset=p.serialiseLanePreset();
                check(preset.getNumBytesAsUTF8()>65536 && presetFile.replaceWithText(preset),
                      "Preset should support embedded samples larger than the legacy XML limit");
                saveImage(*ed,out.getChildFile("Fun Billiards - Custom Drum Samples.png"));
                auto* presets=dynamic_cast<ComboBox*>(ed->findChildWithID("lane-presets"));
                check(presets!=nullptr,"Missing preset menu");
                presets->setSelectedItemIndex(0,sendNotificationSync);
                ready(p);
                check(presets->getTextWhenNothingSelected()=="Init Preset" &&
                      p.materialLabel(0)==glass.getFileName() && p.drumSampleLabel(0)==kick.getFileName(),
                      "Init must retain installed material and drum samples");
            }
            check(glass.moveFileTo(out.getNonexistentChildFile("Moved glass fixture",".wav")) &&
                  kick.moveFileTo(out.getNonexistentChildFile("Moved kick fixture",".wav")),
                  "Could not move the source files for the portability check");
            rb::Processor project;project.prepareToPlay(48000.,256);
            project.setStateInformation(saved.getData(),int(saved.getSize()));
            check(project.materialLabel(0)==glass.getFileName() && project.drumSampleLabel(0)==kick.getFileName() &&
                  project.history().empty() && project.fire(false),"Project could not restore both embedded samples");
            ready(project);
            check(project.latest()->take.left==left && project.latest()->take.right==right,
                  "Project playback changed after moving the sample files");
            rb::Processor preset;preset.prepareToPlay(48000.,256);preset.set("sync",0);
            check(preset.loadLanePreset(presetFile.loadFileAsString()) && preset.drumSampleLabel(0)==kick.getFileName() &&
                  preset.materialLabel(0)==glass.getFileName() && preset.fire(false),"User preset did not restore the sample assignments");
            ready(preset);
            check(preset.latest()->take.left==left && preset.latest()->take.right==right,
                  "Reloaded preset should reproduce the saved stereo samples");
            auto damaged=parseXML(presetFile.loadFileAsString());
            auto* assets=damaged->getChildByName("SAMPLE_ASSETS");
            assets->getFirstChildElement()->setAttribute("data","invalid");
            check(!preset.loadLanePreset(damaged->toString()) && preset.materialLabel(0)==glass.getFileName() &&
                  preset.drumSampleLabel(0)==kick.getFileName(),"A damaged preset must preserve the current assignments");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);
            p.set("sync",0);p.set("bpm",146);p.set("ring",1);
            p.set(rb::kLaneStepIds[4],2);p.set(rb::kDrumIds[2],0x5555);p.set("lanehandoff",15);
            p.set("breaktable",0);p.set("angle",40);p.set("power",.25f);p.set("speed",1.6f);
            p.set("balls",21);p.set(rb::kRackBallMaterialIds[0],4);p.set("prism",1);
            p.set("callpocket",1);p.set("bag0x",.6f);p.set("fill",1);p.set("keymode",1);
            p.set(rb::kTargetIds[0][0],.5f);p.set(rb::kTargetIds[0][2],1);p.set(rb::kTargetIds[0][3],150);
            p.selectMaterialSlot(0,2);p.set("palette",2);
            const auto lane=p.serialiseLanePreset();
            auto ed=makeTestEditor(p);ed->setVisible(true);
            auto* reset=dynamic_cast<TextButton*>(ed->findChildWithID("free-table-reset"));
            auto* table=dynamic_cast<TextButton*>(ed->findChildWithID("mode-table"));
            auto* step=dynamic_cast<TextButton*>(ed->findChildWithID("mode-lane"));
            auto* club=dynamic_cast<TextButton*>(ed->findChildWithID("mode-club"));
            auto* sync=dynamic_cast<ToggleButton*>(ed->findChildWithID("tempo-sync"));
            check(reset && table && step && club && sync && !reset->isVisible(),"Reset must belong to Free Table");
            club->onClick();
            check(!reset->isVisible(),"Reset should also be hidden in Club Game");
            table->onClick();
            check(reset->isVisible() && !p.params().rack.enabled,"Reset should be available in Fixed Targets");
            p.set("callpocket",0);p.set("fill",0);p.set("angle",-21);p.set("power",.7f);
            check(p.fire(false,912),"Could not capture a shot before Reset");ready(p);
            const auto takes=p.takeCount();
            check(takes>0,"Expected a Take Tray entry before Reset");
            p.set("angle",40);p.set("power",.25f);p.set("callpocket",1);p.set("fill",1);
            reset->onClick();
            const auto free=p.params();
            check(free.sync && sync->getToggleState() && std::abs(free.glitch.bpm-120.)<1.e-4 &&
                  !free.glitch.enabled() && !free.fill.enabled && !free.fill.prism && !free.play.call &&
                  !free.play.key && std::abs(free.play.pockets[0].x-rb::pocketDefaults[0].x)<.001,
                  "Reset should restore factory Tempo, Glitch, Fill and Pockets");
            check(free.angle==-21 && std::abs(free.power-.70)<1.e-5 && std::abs(free.speed-1.18)<1.e-5 &&
                  free.rack.enabled && free.rack.balls==15 && free.rack.ballMaterials[0]==0 &&
                  !free.targets[0].passThrough && std::abs(free.targets[0].r-rb::pads[0].r)<1.e-5 &&
                  std::abs(free.targets[0].p.x-rb::pads[0].p.x)<.001,
                  "Reset should restore the shot, moving rack, and fixed targets");
            check(p.serialiseLanePreset()==lane && p.selectedMaterialSlot(0)==2 && p.takeCount()==takes,
                  "Reset changed the Step Lane preset, sample slot, or Take Tray");
            saveImage(*ed,out.getChildFile("Fun Billiards - Free Table Reset.png"));
            sync->setToggleState(false,sendNotificationSync);
            auto* bpm=dynamic_cast<Slider*>(ed->findChildWithID("manual-bpm"));
            check(bpm && bpm->isVisible() && bpm->isEnabled() && bpm->getBottom()<87,
                  "Free Table's header tempo controls did not respond");
            bpm->setValue(177.,sendNotificationSync);
            check(p.params().glitch.bpm==177 && p.get("bpm")==146,"Free Table's new tempo leaked into Step Lane");
            check(p.powerBreak(),"Could not take a Power Break after Reset");ready(p);
            check(std::abs(p.params().speed-1.55)<1.e-5 && std::abs(p.get("speed")-1.6)<1.e-5,
                  "Power Break should use the independent shot speed");
            step->onClick();
            check(!reset->isVisible() && p.params().glitch.ring && p.params().glitch.bpm==146 &&
                  p.params().rack.balls==21 && p.params().rack.ballMaterials[0]==4,
                  "Reset changed Step Lane or its Random Break recipe");
            table->onClick();
            MemoryBlock project;p.getStateInformation(project);
            rb::Processor recall;recall.setStateInformation(project.getData(),int(project.getSize()));
            check(recall.params().glitch.bpm==177 && !recall.params().glitch.ring &&
                  recall.params().rack.balls==15 && recall.get("bpm")==146,
                  "Project recall lost the independent Free Table settings");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);p.set("sync",0);p.set("lanecount",0);
            auto ed=makeTestEditor(p);ed->setVisible(true);
            auto button=[&](const char* id,const char* text)->TextButton*{
                for(auto* c:ed->getChildren()) if(auto* b=dynamic_cast<TextButton*>(c);
                   b && (b->getComponentID()==id || b->getButtonText()==text)) return b;
                return nullptr;
            };
            auto* table=button("mode-table","FREE TABLE");auto* lane=button("mode-lane","STEP LANE");
            auto* lock=dynamic_cast<TextButton*>(ed->findChildWithID("lock-tool"));
            check(table && lane && lock && lane->getX()<table->getX() &&
                  lane->getToggleState() && !table->getToggleState() && p.get("steplane")==1,
                  "A fresh editor must open Step Lane as the first mode");
            check(lock->getButtonText().isEmpty() && lock->getTitle()=="Lock Tool",
                  "The Lock Tool should use an icon and retain its accessible title");
            saveImage(*ed,out.getChildFile("Fun Billiards - Default Step Lane.png"));
            auto* settingsButton=dynamic_cast<TextButton*>(ed->findChildWithID("plugin-settings"));
            auto* settings=ed->findChildWithID("plugin-settings-panel");
            check(settingsButton && settings && !settings->isVisible(),"The settings icon should open a closed panel");
            for(const auto* child:ed->getChildren())
                if(const auto* toggle=dynamic_cast<const ToggleButton*>(child))
                    check(toggle->getButtonText()!="IMPACT FX" && toggle->getButtonText()!="IMPACT VISUALS",
                          "Impact Visuals should be available only in Settings");
            settingsButton->onClick();
            auto* impact=dynamic_cast<ToggleButton*>(settings->findChildWithID("settings-impact-fx"));
            auto* autoUpdate=settings->findChildWithID("settings-auto-update");
            auto* checkUpdate=settings->findChildWithID("settings-check-update");
            auto* viewRelease=settings->findChildWithID("settings-view-release");
            check(settings->isVisible() && impact && autoUpdate && checkUpdate && viewRelease &&
                  autoUpdate->isEnabled()==rb::UpdateCheck::configured() &&
                  checkUpdate->isEnabled()==rb::UpdateCheck::configured() &&
                  viewRelease->isVisible()==rb::UpdateCheck::configured(),"Settings should expose the configured release channel before checking");
            check(impact->getButtonText()=="IMPACT VISUALS","Settings should label the switch as a visual preference");
            const bool showImpact=p.get("impactui")>.5;
            impact->setToggleState(!showImpact,sendNotificationSync);
            check((p.get("impactui")>.5)!=showImpact,"The settings Impact FX toggle should update the project parameter");
            impact->setToggleState(showImpact,sendNotificationSync);
            saveImage(*ed,out.getChildFile("Fun Billiards - Settings.png"));
            ed->keyPressed(KeyPress(KeyPress::spaceKey));
            ed->keyPressed(KeyPress(KeyPress::escapeKey));
            check(!settings->isVisible() && !p.latest(),"Closing settings should leave the stopped transport available");
            table->onClick();
            saveImage(*ed,out.getChildFile("Fun Billiards - Free Table.png"));
            const auto mouse=Desktop::getInstance().getMainMouseSource();
            const auto now=Time::getCurrentTime();
            auto event=[&](Point<float> a,Point<float> b,int flags,bool drag) {
                return MouseEvent(mouse,b,ModifierKeys(flags),0.f,0.f,0.f,0.f,0.f,
                  ed.get(),ed.get(),now,a,now,1,drag);
            };
            auto* gameplay=button("gameplay-tab","GAMEPLAY");
            auto* effects=button("effects-tab","EFFECTS");
            auto* tableTab=button("table-tab","TABLE");
            auto* moving=button("moving-balls","MOVING BALLS");
            auto* fixed=button("fixed-targets","FIXED TARGETS");
            auto* through=button("target-through","PASS THROUGH");
            auto* targetPicker=dynamic_cast<ComboBox*>(ed->findChildWithID("target-picker"));
            auto* targetSize=dynamic_cast<Slider*>(ed->findChildWithID("target-size"));
            auto control=[&](const char* name)->Component* {
                for(auto* child:ed->getChildren()) if(child->getTitle()==name) return child;
                return nullptr;
            };
            auto* angleControl=control("Angle");auto* pitchControl=control("Pitch fall");
            check(gameplay && effects && tableTab && moving && fixed && through && targetPicker && targetSize && angleControl && pitchControl &&
                  gameplay->getToggleState() && angleControl->isVisible() && !pitchControl->isVisible(),"Gameplay should show the shot controls");
            check(moving->getX()<fixed->getX() && moving->getToggleState() && !fixed->getToggleState() &&
                  p.get("breaktable")==1,"Free Table must start on the first, Moving Balls, option");
            effects->onClick();
            check(effects->getToggleState() && pitchControl->isVisible() && !angleControl->isVisible() && !tableTab->isVisible(),
                  "Effect controls should be separate from gameplay");
            saveImage(*ed,out.getChildFile("Fun Billiards - Free Table Effects.png"));
            gameplay->onClick();tableTab->onClick();
            moving->onClick();
            check(moving->getToggleState() && p.params().rack.enabled && !targetPicker->isVisible() && !targetSize->isVisible(),
                  "Moving Balls did not hide fixed-target options");
            const auto beforeRack=rb::setupBreak(p.params().rack.balls);
            const auto objectBall=rb::table::project(beforeRack[1].p);
            ed->mouseDown(event(objectBall,objectBall,ModifierKeys::leftButtonModifier,false));
            ed->mouseUp(event(objectBall,objectBall,0,false));
            auto* rackMaterial=dynamic_cast<ComboBox*>(ed->findChildWithID("rack-ball-material"));
            check(rackMaterial && rackMaterial->isVisible(),"Clicking an object ball should expose its material selector");
            rackMaterial->setSelectedId(rb::types+1,sendNotificationSync);
            const auto soundingRack=rb::traceBreak(p.params()).bodies;
            check(soundingRack[1].material==rb::types-1 && soundingRack[1].mass==beforeRack[1].mass &&
                  soundingRack[2].material==beforeRack[2].material && p.history().empty(),
                  "Changing a ball's material must change its own sound without firing or changing its physics");
            saveImage(*ed,out.getChildFile("Fun Billiards - Moving Balls.png"));
            fixed->onClick();
            auto& woodIds=rb::kTargetIds[1];
            p.moveTarget(1,{.42,rb::pads[1].r+rb::radius});
            p.resizeTarget(1,200);
            check(p.get(woodIds[3])==100.,"Target resizing should stop at the table edge");
            p.moveTarget(1,rb::pads[1].p);
            button("shot-tab","SHOT")->onClick();
            const auto wood=rb::table::project(p.params().targets[1].p);
            const auto destination=wood.translated(35.f,-26.f);
            ed->mouseDown(event(wood,wood,ModifierKeys::leftButtonModifier,false));
            ed->mouseDrag(event(wood,destination,ModifierKeys::leftButtonModifier,true));
            ed->mouseUp(event(wood,destination,0,true));
            check(targetPicker->getSelectedId()==2 && targetSize->isVisible() && p.history().empty() && !p.busy.load() &&
                  (p.params().targets[1].p-rb::table::unproject(destination)).len()<.002,
                  "Dragging a fixed target should select and move it without firing");
            targetSize->setValue(150.,sendNotificationSync);
            check(std::abs(p.params().targets[1].r-rb::pads[1].r*1.5)<1.e-8 &&
                  p.params().targets[0].r==rb::pads[0].r,"Size must apply only to the selected target");
            targetPicker->setSelectedId(1,sendNotificationSync);
            check(targetSize->getValue()==100.,"Selecting another target should display its own size");
            targetPicker->setSelectedId(2,sendNotificationSync);
            check(targetSize->getValue()==150.,"Selecting the resized target should recall its size");
            through->onClick();
            check(through->getToggleState() && p.get(woodIds[2])==1 && !p.params().targets[0].passThrough,
                  "Pass-through should apply only to the selected target");
            MemoryBlock targetState;p.getStateInformation(targetState);
            p.set(woodIds[2],0);p.set(woodIds[3],100);p.moveTarget(1,rb::pads[1].p);p.set("breaktable",1);p.set("steplane",1);
            p.set(rb::kRackBallMaterialIds[0],0);
            p.setStateInformation(targetState.getData(),int(targetState.getSize()));
            check(p.get("steplane")==0 && p.get("breaktable")==0 && p.get(woodIds[3])==150. &&
                  p.params().targets[1].passThrough && p.params().rack.ballMaterials[0]==rb::types &&
                  (p.params().targets[1].p-rb::table::unproject(destination)).len()<.002,
                  "Saved Free Table mode and target settings did not survive state restore");
            saveImage(*ed,out.getChildFile("Fun Billiards - Fixed Target Setup.png"));
            const auto previousXml=AudioProcessor::getXmlFromBinary(targetState.getData(),int(targetState.getSize()));
            auto earlier=ValueTree::fromXml(*previousXml);
            earlier.removeChild(earlier.getChildWithProperty("id",woodIds[3]),nullptr);
            AudioProcessor::copyXmlToBinary(*earlier.createXml(),targetState);
            p.setStateInformation(targetState.getData(),int(targetState.getSize()));
            check(p.params().targets[1].r==rb::pads[1].r,"Projects created before target sizing should restore the default radius");
            button("shot-tab","SHOT")->onClick();
            const auto down=rb::table::project({.30,.4}), to=down.translated(45,20);
            const auto angle=p.get("angle");
            const auto force=p.get("power");
            ed->mouseDown(event(down,down,ModifierKeys::rightButtonModifier,false));
            ed->mouseDrag(event(down,to,ModifierKeys::rightButtonModifier,true));
            ed->mouseUp(event(down,to,0,true));
            check(!p.busy.load() && p.get("angle")==angle && p.history().empty(),"Right drag accidentally fired");
            ed->mouseDown(event(down,down,ModifierKeys::leftButtonModifier,false));
            ed->mouseDrag(event(down,to,ModifierKeys::leftButtonModifier,true));
            saveImage(*ed,out.getChildFile("Fun Billiards - Cue Force.png"));
            lane->onClick();
            ed->mouseUp(event(down,to,0,true));
            check(!p.busy.load() && p.history().empty() && std::abs(p.get("angle")-angle)<1.e-5 &&
                  std::abs(p.get("power")-force)<1.e-5,
                  "Changing mode during a pull must cancel it and restore the previous shot settings");
            check(lane->getToggleState()&&!table->getToggleState() && p.params().lane.enabled,"Mode rail selection broken");
            lock->setToggleState(true,dontSendNotification);
            const auto q=rb::table::project(rb::laneSlot(1,8)).translated(17,0);
            ed->mouseDown(event(q,q,ModifierKeys::leftButtonModifier,false));ed->mouseUp(event(q,q,0,false));
            check((p.laneLocks()&(1u<<1)) && p.get(rb::kLaneStepIds[1])==0,"8-step hitbox or lock on rest broken");
            table->onClick();lane->onClick();
            check(!lock->getToggleState() && (p.laneLocks()&(1u<<1)),"Mode switch should exit the lock tool, not unlock slots");
            const Point<float> chip{215.f,438.f}; // Wood material chip
            ed->mouseDown(event(chip,chip,ModifierKeys::leftButtonModifier,false));
            ed->mouseDown(event(q,q,ModifierKeys::leftButtonModifier,false));ed->mouseUp(event(q,q,0,false));
            check(p.get(rb::kLaneStepIds[1])==2,"Clicking a material chip did not update brush");
            p.set(rb::kLaneStepIds[1],rb::types+2);
            p.set(rb::kLanePitchIds[1],7);p.set(rb::kLaneGainIds[1],-4);
            p.set(rb::kLaneFxIds[1],rb::LaneReverse);
            const Point<float> ironChip{330.f,438.f};
            ed->mouseDown(event(ironChip,ironChip,ModifierKeys::leftButtonModifier,false));
            check(ed->findChildWithID("lane-material")==nullptr && p.get(rb::kLaneStepIds[1])==rb::types+3,
                  "The material chips should work without a second selector");
            const Point<float> rubberChip{560.f,438.f};
            ed->mouseDown(event(rubberChip,rubberChip,ModifierKeys::leftButtonModifier,false));
            check(p.get(rb::kLaneStepIds[1])==rb::types+5 && p.get(rb::kLanePitchIds[1])==7 &&
                  std::abs(p.get(rb::kLaneGainIds[1])+4)<1.e-4 && p.get(rb::kLaneFxIds[1])==rb::LaneReverse &&
                  (p.laneLocks()&(1u<<1)),"Changing the selected material changed other ball settings");
            const auto other=rb::table::project(rb::laneSlot(0,8));
            ed->mouseDown(event(other,other,ModifierKeys::leftButtonModifier,false));ed->mouseUp(event(other,other,0,false));
            check(p.get(rb::kLaneStepIds[0])==2 && p.get(rb::kLaneStepIds[1])==rb::types+5,
                  "Selecting another ball should preserve both materials");
            const auto qp=rb::table::project(rb::laneSlot(3,8));
            ed->mouseMove(event(qp,qp,0,false));
            auto* fileTarget=dynamic_cast<FileDragAndDropTarget*>(ed.get());
            check(fileTarget!=nullptr,"Missing editor file drop target");
            fileTarget->fileDragEnter({"Demo.wav"},800,578);
            saveImage(*ed,out.getChildFile("Fun Billiards - Step Lane.png"));
            fileTarget->fileDragExit({"Demo.wav"});
            auto* handoff=static_cast<ComboBox*>(ed->findChildWithID("lane-handoff"));
            auto* breaks=dynamic_cast<TextButton*>(ed->findChildWithID("lane-break-tab"));
            check(handoff && breaks,"Missing Break menu under test");
            breaks->onClick();
            handoff->setSelectedId(7,sendNotificationSync);
            check(p.get("lanehandoff")==6,"New menu renderer disrupted selection");
            auto& look=ed->getLookAndFeel();
            int width=0,rowHeight=0;
            look.getIdealPopupMenuItemSize("Break @ 06",false,24,width,rowHeight);
            check(width>=100 && rowHeight>=29,"Popup style did not allow enough room for menu rows");
            auto preview=ed->createComponentSnapshot(ed->getLocalBounds());
            Graphics g(preview);
            constexpr int px=500,py=283,pw=155;
            g.setColour(Colours::black.withAlpha(.45f));g.fillRoundedRectangle(float(px+2),float(py+3),float(pw),float(5*rowHeight+12),6);
            {
                Graphics::ScopedSaveState saved(g);
                g.reduceClipRegion(px,py,pw,5*rowHeight+12);g.setOrigin(px,py);
                look.drawPopupMenuBackground(g,pw,5*rowHeight+12);
                for(int i=0;i<5;++i)
                    look.drawPopupMenuItem(g,{6,6+i*rowHeight,pw-12,rowHeight},
                        false,i!=4,i==1,i==2,false,String("Break @ ")+String(i==4?9:4+i).paddedLeft('0',2),{},nullptr,nullptr);
            }
            auto path=out.getChildFile("Fun Billiards - Dropdown Detail.png");path.deleteFile();
            auto stream=path.createOutputStream();PNGImageFormat fmt;
            check(stream!=nullptr && fmt.writeImageToStream(preview,*stream),"Popup preview failed");
            table->onClick();
            auto* fire=button("shot","FIRE");
            auto* forceControl=dynamic_cast<Slider*>(control("Force"));
            auto* angleSlider=dynamic_cast<Slider*>(control("Angle"));
            check(fire && forceControl && angleSlider,"Free Table shot controls are missing");
            for(const bool moves:{false,true}) {
                (moves?moving:fixed)->onClick();
                angleSlider->setValue(0,sendNotificationSync);
                forceControl->setValue(.20,sendNotificationSync);
                const Rectangle<int> meter{569,577,113,13};
                const auto low=ed->createComponentSnapshot(meter);
                forceControl->setValue(.70,sendNotificationSync);
                const auto high=ed->createComponentSnapshot(meter);
                check(low.getPixelAt(63,6)!=high.getPixelAt(63,6),"The table meter did not follow the right-hand Force slider");
                const auto previous=p.history().size();
                const auto cue=rb::table::project(moves?rb::breakStart:rb::start);
                const auto target=cue.translated(0.f,-75.f);
                ed->mouseMove(event(target,target,0,false));
                check(!p.busy.load() && p.history().size()==previous && p.get("angle")==0 && std::abs(p.get("power")-.70)<1.e-5,
                      "Passing the mouse across the table changed the manual settings or fired");
                ed->mouseExit(event(target,target,0,false));
                saveImage(*ed,out.getChildFile(moves?"Fun Billiards - Moving Cue.png":"Fun Billiards - Fixed Cue.png"));
                fire->onClick();ready(p);
                check(p.history().size()==previous+1 && p.get("angle")==0 && std::abs(p.get("power")-.70)<1.e-5,
                      "Free Table Play did not keep the right-hand manual settings after hover");
                p.stop();
                ed->mouseDown(event(target,target,ModifierKeys::leftButtonModifier,false));
                ed->mouseUp(event(target,target,0,false));
                check(p.history().size()==previous+1 && !p.busy.load() &&
                      p.get("angle")==-90 && std::abs(p.get("power")-.70)<1.e-5,
                      "Click-to-aim should update Angle without changing Force or firing");
            }
            fixed->onClick();
            const auto pullStart=rb::table::project({.30,.35}), pullEnd=pullStart.translated(0.f,81.f);
            angleSlider->setValue(30,sendNotificationSync);
            const auto previous=p.history().size();
            ed->mouseDown(event(pullStart,pullStart,ModifierKeys::leftButtonModifier,false));
            ed->mouseDrag(event(pullStart,pullEnd,ModifierKeys::leftButtonModifier,true));
            check(p.history().size()==previous && !p.busy.load() && angleSlider->getValue()==-90 &&
                  std::abs(forceControl->getValue()-.50)<1.e-5 &&
                  p.get("angle")==-90 && std::abs(p.get("power")-.50)<1.e-5,
                  "Pulling the cue should update the displayed controls before firing");
            check(ed->keyPressed(KeyPress(KeyPress::escapeKey)),"Escape did not cancel a table pull");
            ed->mouseUp(event(pullStart,pullEnd,0,true));
            check(p.history().size()==previous && !p.busy.load() && p.get("angle")==30 && std::abs(p.get("power")-.70)<1.e-5,
                  "Cancelling a pull should restore the manual settings and prevent release from firing");
            ed->mouseDown(event(pullStart,pullStart,ModifierKeys::leftButtonModifier,false));
            ed->mouseDrag(event(pullStart,pullEnd,ModifierKeys::leftButtonModifier,true));
            ed->mouseUp(event(pullStart,pullEnd,0,true));ready(p);
            check(p.history().size()==previous+1 && p.get("angle")==-90 && std::abs(p.get("power")-.50)<1.e-5,
                  "Releasing a half pull did not fire with the correct direction and force");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,256);p.set("sync",0);
            p.set("steplane",0);p.set("breaktable",0);
            check(p.fire(false,923),"Stop race fixture could not launch");
            p.stop();ready(p);
            AudioBuffer<float> b(2,256);MidiBuffer midi;p.processBlock(b,midi);
            check(p.history().size()==1 && p.playedSamples.load()==-1 && b.getMagnitude(0,0,256)==0.f,
                "Stopping while rendering must cancel playback but keep the captured take");
            p.stop();
            check(p.fire(false,927),"Play after stop rejected");ready(p);p.processBlock(b,midi);
            check(p.playedSamples.load()==256,"A prior stop suppressed a newer launch");
        }
        {
            struct StoppedHost final:AudioPlayHead {
                Optional<PositionInfo> getPosition() const override {
                    PositionInfo p;p.setBpm(128.);p.setPpqPosition(0.);p.setIsPlaying(false);return p;
                }
            } host;
            rb::Processor p;p.setPlayHead(&host);p.prepareToPlay(48000.,512);
            p.set("steplane",1);p.set(rb::kLaneStepIds[6],3);
            check(p.fire(false,98131),"Production take fixture did not generate");ready(p);
            auto prior=p.latest();
            const auto count=p.history().size();
            check(p.resetClub(),"Could not set up club game");
            auto ed=makeTestEditor(p);ed->setVisible(true);
            auto* club=dynamic_cast<TextButton*>(ed->findChildWithID("mode-club"));
            auto* lane=dynamic_cast<TextButton*>(ed->findChildWithID("mode-lane"));
            auto* again=dynamic_cast<TextButton*>(ed->findChildWithID("club-new-rack"));
            auto* shoot=dynamic_cast<TextButton*>(ed->findChildWithID("shot"));
            check(club && lane && again && shoot,"Missing club editor controls");
            club->onClick();
            check(club->getToggleState() && p.get("steplane")==1 && again->isVisible(),"Game entry changed production mode state");
            const auto cue=rb::table::project(p.currentClub().balls.front().p);
            const auto target=cue.translated(0.f,100.f);
            const auto now=Time::getCurrentTime();
            ed->mouseMove(MouseEvent(Desktop::getInstance().getMainMouseSource(),target,ModifierKeys{},0.f,0.f,0.f,0.f,0.f,
                                     ed.get(),ed.get(),now,target,now,0,false));
            check(!p.busy.load() && p.currentClub().shots==0,"Hovering over the table should only aim the cue");
            saveImage(*ed,out.getChildFile("Fun Billiards - Club Game.png"));
            shoot->onClick();ready(p);
            const auto hoverShot=p.latestClub();
            check(hoverShot && hoverShot->clip->take.scene.frames.size()>1,"The hover-aimed shot did not launch");
            const auto expected=rb::traceBreak(rb::clubShotParams(90.,.76,515921u),&hoverShot->before.balls);
            const auto actual=hoverShot->clip->take.scene.frames[1].positions[0];
            check((actual-expected.frames[1].positions[0]).len()<1.e-6,"SHOOT did not use the hovered direction at the current force");
            again->onClick();
            AudioBuffer<float> b(2,512);MidiBuffer midi;
            const double angles[]{143.75,83.75,2.5}, force[]{1.,1.,.63};
            for(int i=0;i<3;++i) {
                check(p.shootClub(angles[i],force[i]),"Club shot was rejected");ready(p);
                auto r=p.latestClub();
                check(r && r->clip->id<0 && !r->clip->sync,"Club audio was scheduled on the host beat");
                p.processBlock(b,midi);
                check(p.playedSamples.load()==512 && p.tempo()==128.,"Stopped host failed to start game preview");
                double peak=0.;
                for(int j=0;j<1600 && p.playedSamples.load()>=0;++j) {
                    p.processBlock(b,midi);peak=std::max(peak,double(b.getMagnitude(0,0,512)));
                }
                check(p.playedSamples.load()==-1 && peak>.025,"Game preview inaudible or did not end");
            }
            auto r=p.latestClub();
            check(r && r->after.won && r->after.score==1350 && r->winTime>=0 && p.clubPersonalBest()==1350,
                "Actual winning round did not record its score");
            check(!p.canShootClub() && p.history().size()==count && p.latest()==prior && p.get(rb::kLaneStepIds[6])==3,
                "Game changed saved production take or pattern");
            lane->onClick();club->onClick();
            saveImage(*ed,out.getChildFile("Fun Billiards - Club Game Victory.png"));
            WavAudioFormat wav;
            auto audioFile=out.getChildFile("Fun Billiards - Victory Shot.wav");audioFile.deleteFile();
            auto stream=audioFile.createOutputStream();
            std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(),48000,2,24,{},0));
            check(writer!=nullptr,"No victory WAV writer");stream.release();
            AudioBuffer<float> copy(2,int(r->clip->take.left.size()));
            copy.copyFrom(0,0,r->clip->take.left.data(),copy.getNumSamples());
            copy.copyFrom(1,0,r->clip->take.right.data(),copy.getNumSamples());
            check(writer->writeFromAudioSampleBuffer(copy,0,copy.getNumSamples()),"Victory WAV export failed");
            again->onClick();
            check(p.currentClub().score==0 && p.currentClub().balls.size()==7 && p.clubPersonalBest()==1350 &&
                  p.history().size()==count,"New rack incorrectly changed high score or production history");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,512);p.set("steplane",1);p.set("bpm",128);p.set("sync",0);
            auto ed=makeTestEditor(p);ed->setVisible(true);
            auto* menu=dynamic_cast<ComboBox*>(ed->findChildWithID("lane-presets"));
            auto* viewport=dynamic_cast<Viewport*>(ed->findChildWithID("fx-viewport"));
            auto* controls=dynamic_cast<TextButton*>(ed->findChildWithID("lane-controls-heading"));
            auto* rack=dynamic_cast<TextButton*>(ed->findChildWithID("sample-rack-heading"));
            auto* rackPreview=ed->findChildWithID("sample-preview-0");
            auto* savePreset=ed->findChildWithID("save-lane-preset");
            auto* previous=dynamic_cast<TextButton*>(ed->findChildWithID("previous-preset"));
            auto* next=dynamic_cast<TextButton*>(ed->findChildWithID("next-preset"));
            check(menu && savePreset && savePreset->isVisible() && savePreset->getRight()<menu->getX() &&
                previous && next && previous->isVisible() && next->isVisible() &&
                menu->getNumItems()==57 && previous->getX()>menu->getRight() && next->getX()>previous->getRight(),
                "Preset save and navigation controls must flank the selector in section 01");
            check(menu->getItemText(0)=="Init Preset","Init Preset must be the first menu item");
            menu->setSelectedItemIndex(0,sendNotificationSync);
            check(menu->getTextWhenNothingSelected()=="Init Preset" && !p.latest() && p.takeCount()==0,
                  "Loading Init while stopped must leave playback stopped");
            auto* breakButton=dynamic_cast<TextButton*>(ed->findChildWithID("lane-break-button"));
            check(rack && breakButton && breakButton->getButtonText()=="BREAK OFF","Init should have no configured Break");
            breakButton->onClick();
            check(p.params().lane.playsBreak() && p.params().lane.handoff==9 && p.params().lane.breakEnd==16 &&
                  ed->findChildWithID("lane-handoff")->isVisible() && !p.latest(),
                  "Pressing Break Off should place and enable a default range and open its controls");
            rack->onClick(); // Restore the split sidebar for the FX layout checks below.
            next->onClick();
            check(menu->getTextWhenNothingSelected()=="Pocket Dust" && p.get("drumsenabled")==0 && !p.latest() && p.takeCount()==0,
                  "Next preset should start at the first factory preset without starting playback");
            previous->onClick();
            check(menu->getTextWhenNothingSelected()=="One More Rack" && p.get("drumsenabled")==1,"Previous preset should wrap to the last factory preset");
            next->onClick();
            check(menu->getTextWhenNothingSelected()=="Pocket Dust" && p.get("drumsenabled")==0,"Next preset should wrap to the first factory preset");
            menu->setSelectedId(3,sendNotificationSync);
            check(p.params().lane.count()==8 && p.get("bpm")==128 && p.params().lane.fxMask[4]==
                 (rb::LaneStutter|rb::LaneCrush),"Loading Rust preset did not install pattern or preserve tempo");
            auto* edit=dynamic_cast<TextButton*>(ed->findChildWithID("lane-fx-tab"));
            check(edit && edit->getButtonText()=="FX" && viewport && controls && rack && rackPreview && rackPreview->isVisible(),
                  "Missing unified FX tab or sidebar headings");
            auto* fxPanel=viewport->getViewedComponent();
            auto* cell=dynamic_cast<ComboBox*>(fxPanel->findChildWithID("step-fx-picker"));
            auto* fxDice=dynamic_cast<TextButton*>(fxPanel->findChildWithID("fx-dice"));
            check(cell && cell->getText()=="Global" && fxDice,"FX should start with the Global target");
            check(cell->getItemText(0)=="Global" && cell->getItemText(1)=="All occupied steps" &&
                  cell->getItemText(2)=="Step 01","Batch FX must appear directly under Global, before the numbered steps");
            edit->onClick();
            check(viewport->isVisible() && !rackPreview->isVisible() &&
                  !viewport->getVerticalScrollBar().isVisible(),"Opening FX should expand controls and collapse Sample Rack");
            const auto fullHeight=viewport->getHeight();
            rack->onClick();
            check(rackPreview->isVisible() && viewport->getHeight()<fullHeight && viewport->getVerticalScrollBar().isVisible(),
                  "Opening Sample Rack must make compact FX scrollable");
            viewport->setViewPosition(0,fxPanel->getHeight());
            check(viewport->getViewPositionY()>0 && viewport->getViewArea().getBottom()==fxPanel->getHeight(),
                  "The compact FX viewport must scroll down through the last controls");
            controls->onClick();
            check(!rackPreview->isVisible() && viewport->getHeight()==fullHeight && viewport->getViewPositionY()==0,
                  "Expanding controls must reveal the full FX form");
            cell->setSelectedItemIndex(1,sendNotificationSync);
            const auto ball=rb::table::project(rb::laneSlot(4,8));
            const auto mouse=Desktop::getInstance().getMainMouseSource();
            const auto now=Time::getCurrentTime();
            const auto ballEvent=[&](int mods) {
                return MouseEvent(mouse,ball,ModifierKeys(mods),0.f,0.f,0.f,0.f,0.f,
                                  ed.get(),ed.get(),now,ball,now,1,false);
            };
            ed->mouseDown(ballEvent(ModifierKeys::leftButtonModifier));
            ed->mouseUp(ballEvent(0));
            check(cell->getText()=="Step 05","Clicking an occupied ball in batch FX must select its individual step");
            ToggleButton* ring=nullptr;
            for(auto* c:fxPanel->getChildren()) if(auto* b=dynamic_cast<ToggleButton*>(c);b&&b->isVisible()&&b->getButtonText()=="RING MOD") ring=b;
            check(ring && bool(ring->onClick),"Missing per-cell Ring toggle");
            ring->setToggleState(true,dontSendNotification);ring->onClick();
            check(p.params().lane.fxMask[4]==(rb::LaneStutter|rb::LaneCrush|rb::LaneRing) &&
                  p.params().lane.fxMask[2]==rb::LaneCrush,"Per-cell edit affected the wrong cell");
            const auto serialised=p.serialiseLanePreset();
            rb::Processor fresh;fresh.prepareToPlay(48000.,512);fresh.set("steplane",1);fresh.set("bpm",160);
            check(fresh.loadLanePreset(serialised) && fresh.get("bpm")==160 && fresh.params().lane.fxMask==p.params().lane.fxMask &&
                fresh.params().lane.fxMix==p.params().lane.fxMix && fresh.params().lane.steps==p.params().lane.steps,"User preset round trip failed");
            check(!fresh.loadLanePreset("<FUN_BILLIARDS_LANE schema=\"1\"/>") &&
                fresh.params().lane.fxMask==p.params().lane.fxMask,"Invalid preset partially changed the pattern");
            rack->onClick();
            saveImage(*ed,out.getChildFile("Fun Billiards - Step FX.png"));
            check(p.fire(false),"Preset shot not playable");ready(p);
            auto clip=p.latest();
            check(clip && clip->take.audibleHits==3 && clip->take.scene.hits[1].glitched &&
                saveLaneTake(p).file.copyFileTo(out.getChildFile("Fun Billiards - Rust Ratchet.wav")),"Preset audio export missing");
            AudioBuffer<float> buffer(2,512);MidiBuffer midi;
            for(int i=0;i<14;++i) p.processBlock(buffer,midi);
            const auto phase=p.playedSamples.load();
            const auto takes=p.takeCount();
            next->onClick();ready(p);
            auto nextClip=p.latest();
            check(menu->getTextWhenNothingSelected()=="Neon Replies" && nextClip && nextClip->id!=clip->id &&
                  nextClip->take.left!=clip->take.left && p.playedSamples.load()==phase &&
                  p.audibleClip.load()==nextClip->id && p.takeCount()==takes,
                  "Next changed the preset label without immediately replacing the playing audio at the same phase");
            p.processBlock(buffer,midi);
            const auto& audio=nextClip->loopAudio[0].empty()?nextClip->take.left:nextClip->loopAudio[0];
            for(int i=240;i<buffer.getNumSamples();++i)
                check(buffer.getSample(0,i)==audio[size_t(phase+i)],"The next preset did not reach the audio output");
            MemoryBlock state;p.getStateInformation(state);
            fresh.setStateInformation(state.getData(),int(state.getSize()));
            check(fresh.params().lane.fxMask==p.params().lane.fxMask,"Lane FX project recall failed");
            menu->setSelectedId(2,sendNotificationSync);ready(p);
            const auto glass=p.latest();
            check(menu->getTextWhenNothingSelected()=="Glass Pickup" && glass && glass->id!=nextClip->id &&
                  p.audibleClip.load()==glass->id && p.takeCount()==takes,
                  "Choosing a preset from the menu should also replace the playing audio immediately");
            check(saveLaneTake(p).file.copyFileTo(out.getChildFile("Fun Billiards - Glass Pickup.wav")),"Glass preview missing");
            const auto filePhase=p.playedSamples.load();
            check(p.loadLanePreset(serialised),"User preset failed to load during playback");ready(p);
            const auto restored=p.latest();
            check(restored && restored->id!=glass->id && restored->take.left==clip->take.left &&
                p.playedSamples.load()==filePhase && p.takeCount()==takes+1,"User preset did not replace the loop in place");
            p.setLaneGain(4,-21.f);p.setLaneGain(4,-29.f);
            const auto gainEdit=waitForLoopEdit(p,restored);
            check(gainEdit && gainEdit->id!=restored->id && std::abs(gainEdit->take.lane.gainDb[4]+29.)<1.e-4 &&
                  gainEdit->take.left!=restored->take.left && gainEdit->take.laneBpm==restored->take.laneBpm &&
                  p.playedSamples.load()==filePhase && p.takeCount()==takes+1,
                  "Step volume edits must update the playing loop at the current beat without saving");
            p.set(rb::kLanePanIds[4],38);
            const auto panEdit=waitForLoopEdit(p,gainEdit);
            check(panEdit && panEdit->id!=gainEdit->id && panEdit->take.lane.pan[4]==38 &&
                  panEdit->take.right!=gainEdit->take.right && p.playedSamples.load()==filePhase &&
                  p.takeCount()==takes+1,"Changing Pan should update the running loop at the current beat");
            p.set(rb::kLanePaletteIds[4],3);
            const auto bankEdit=waitForLoopEdit(p,panEdit);
            check(bankEdit && bankEdit!=panEdit && bankEdit->take.lane.paletteOverrides[4]==2 &&
                  bankEdit->take.left!=panEdit->take.left && p.playedSamples.load()==filePhase &&
                  p.takeCount()==takes+1,"Changing a ball's bank should update the running loop at the current beat");
            const auto unrolled=p.params();
            fxDice->onClick();
            const auto stepRoll=waitForLoopEdit(p,bankEdit);
            const auto stepFx=p.params();
            check(stepRoll && stepRoll!=bankEdit && stepRoll->take.left!=bankEdit->take.left &&
                  stepFx.lane.fxMask[4]>0 && stepFx.lane.fxMask[4]!=unrolled.lane.fxMask[4] &&
                  stepFx.lane.fxMix[4]>=30 && stepFx.lane.fxMix[4]<=80 &&
                  stepFx.lane.fxMask[2]==unrolled.lane.fxMask[2] && stepFx.glitch.mix==unrolled.glitch.mix &&
                  p.playedSamples.load()==filePhase && p.takeCount()==takes+1,
                  "Rolling a single step should change its live FX without touching other steps or saving a take");
            Thread::sleep(500);Timer::callPendingTimersSynchronously();
            cell->setSelectedId(1,sendNotificationSync);
            fxDice->onClick();
            const auto globalFx=p.params();
            check(globalFx.glitch.enabled() && globalFx.glitch.mix>=.299 && globalFx.glitch.mix<=.801 &&
                  globalFx.lane.fxMask==stepFx.lane.fxMask && globalFx.lane.fxMix==stepFx.lane.fxMix,
                  "Rolling Global must leave all per-step overrides in place");
            Thread::sleep(500);Timer::callPendingTimersSynchronously();
            cell->setSelectedId(18,sendNotificationSync);
            fxDice->onClick();
            const auto allFx=p.params();
            for(size_t i=0;i<allFx.lane.steps.size();++i) {
                const bool occupied=i<size_t(allFx.lane.count()) && allFx.lane.steps[i]>0;
                check(occupied?(allFx.lane.fxMask[i]>0 && allFx.lane.fxMask[i]!=globalFx.lane.fxMask[i] &&
                                allFx.lane.fxMix[i]>=30 && allFx.lane.fxMix[i]<=80):
                               (allFx.lane.fxMask[i]==globalFx.lane.fxMask[i] && allFx.lane.fxMix[i]==globalFx.lane.fxMix[i]),
                      "Rolling all occupied steps must skip empty and hidden steps");
            }
            check(allFx.lane.steps==unrolled.lane.steps && allFx.glitch.mix==globalFx.glitch.mix,
                  "Step FX dice must preserve the pattern and Global mix");
            check(p.loadFactoryLane(30),"Layered drum preset could not load while playing");ready(p);
            const auto layers=p.latest();
            check(layers && layers->take.lane.drumsEnabled && !layers->take.lane.laneMute &&
                  layers->take.drumHits>0 && layers->take.audibleHits>layers->take.drumHits,"Layered preset should play drums and billiards");
            p.set("drumlevel",.20f);
            const auto drumEdit=waitForLoopEdit(p,layers);
            check(drumEdit && drumEdit->id!=layers->id && std::abs(drumEdit->take.lane.drumLevel-.20)<1.e-4 &&
                drumEdit->take.left!=layers->take.left && drumEdit->take.lane.steps==layers->take.lane.steps,
                "Drum volume did not update independently during paired playback");
            p.set("lanecount",0);p.set("lanelocks",1);p.set("kicksolo",1);p.set("reverse",1);
            p.set(rb::kLaneStepIds[15],2);p.set(rb::kLanePanIds[15],-50);p.set(rb::kLaneFxIds[15],rb::LaneRing);
            const auto initPhase=p.playedSamples.load();
            menu->setSelectedItemIndex(0,sendNotificationSync);ready(p);
            const auto initClip=p.latest();
            const auto init=p.params();
            const rb::LaneSettings defaults;
            check(menu->getTextWhenNothingSelected()=="Init Preset" && init.lane.count()==16 &&
                  init.lane.steps==std::array<int,16>{} && !init.lane.drumsEnabled && init.lane.drumMasks==defaults.drumMasks,
                  "Init must clear both grids");
            check(init.lane.pan==defaults.pan && init.lane.semitones==defaults.semitones &&
                  std::all_of(init.lane.gainDb.begin(),init.lane.gainDb.end(),[](double gain){return std::abs(gain)<1.e-4;}),
                  "Init must reset per-ball controls");
            check(init.lane.fxMask==defaults.fxMask && init.lane.fxMix==defaults.fxMix &&
                  init.lane.fxReverse==defaults.fxReverse && !init.glitch.enabled() && p.laneLocks()==0 && p.get("kicksolo")==0,
                  "Init must reset FX, locks and mixer controls");
            check(p.get("bpm")==128 && !init.sync,"Init must preserve tempo settings");
            check(initClip && initClip!=drumEdit && initClip->take.audibleHits==0 && initClip->take.left.empty() &&
                  p.audibleClip.load()==initClip->id && p.playedSamples.load()==initPhase && p.takeCount()==takes+1,
                  "Loading Init while playing must immediately replace the old loop with silence at the current phase");
        }
        {
            rb::Processor p;p.prepareToPlay(48000.,512);p.set("steplane",1);p.set("bpm",128);p.set("sync",0);
            auto ed=makeTestEditor(p);ed->setVisible(true);
            auto* menu=dynamic_cast<ComboBox*>(ed->findChildWithID("lane-presets"));
            for(int index:{31,39,47}) {
                p.stop();
                menu->setSelectedId(index,sendNotificationSync);
                auto lane=p.params().lane;
                check(lane.drumsEnabled && p.get("bpm")==128 && lane.drumMasks[0]&&lane.drumMasks[1],"Nested beat menu did not load");
                check(p.fire(false,11803),"Factory beat was silent");ready(p);
                auto take=p.latest();const char* names[]{"Tape Kitchen","808 Evening","Steel Four"};
                check(take && take->take.drumHits>=5 && saveLaneTake(p).file.copyFileTo(out.getChildFile(String("Beat - ")+names[(index-31)/8]+".wav")),
                    "Beat export missing");
            }
            const auto corner=Point<float>(173.f,277.f),now=Point<float>(173.f,339.f);
            const auto time=Time::getCurrentTime();
            const auto before=p.params().lane.drumMasks;
            const auto mouse=Desktop::getInstance().getMainMouseSource();
            for(auto xy:{corner,now}) {
                auto e=MouseEvent(mouse,xy,ModifierKeys(ModifierKeys::leftButtonModifier),0.f,0.f,0.f,0.f,0.f,ed.get(),ed.get(),time,xy,time,1,false);
                ed->mouseDown(e);ed->mouseUp(e);
            }
            const auto updated=p.params().lane.drumMasks;
            check(updated[0]==(before[0]^1) && updated[1]==(before[1]^1) && updated[2]==before[2],
                "Drum grid modified the wrong row or step");
            saveImage(*ed,out.getChildFile("Fun Billiards - Drum Rack.png"));
            rb::Processor recall;
            check(recall.loadLanePreset(p.serialiseLanePreset()) && recall.get(rb::kDrumIds[1])==updated[1] &&
                  recall.get("drumkit")==2,"Drum preset round trip failed");
            auto legacy=parseXML(p.serialiseLanePreset());
            legacy->setAttribute("schema",1);
            for(auto* id:rb::kDrumIds) legacy->removeAttribute(id);
            check(recall.loadLanePreset(legacy->toString()) && recall.get("drumsenabled")==0 && recall.get(rb::kDrumIds[1])==0,
                "Legacy lane preset should clear the drum layer");

            const auto hatPoint=[](int step,int count) {
                return Point<float>{160.f+(step+.5f)*490.f/count,402.f};
            };
            const auto paintHat=[&](int from,int to,int count,int modifier,bool retrace) {
                const auto start=hatPoint(from,count),end=hatPoint(to,count);
                const auto event=[&](Point<float> point,int flags,bool dragged) {
                    return MouseEvent(mouse,point,ModifierKeys(flags),0.f,0.f,0.f,0.f,0.f,
                                      ed.get(),ed.get(),time,start,time,1,dragged);
                };
                ed->mouseDown(event(start,modifier,false));
                ed->mouseDrag(event(end,modifier,true));
                if(retrace) ed->mouseDrag(event(start,modifier,true));
                ed->mouseUp(event(retrace?start:end,0,true));
            };
            AudioBuffer<float> brushBlock(2,512);MidiBuffer brushMidi;p.processBlock(brushBlock,brushMidi);
            const auto beforeBrush=p.latest();
            const auto brushPhase=p.playedSamples.load();
            const auto brushTakes=p.takeCount();
            p.set(rb::kDrumIds[2],1);
            paintHat(0,15,16,ModifierKeys::leftButtonModifier,true);
            check(unsigned(p.get(rb::kDrumIds[2]))==0xffffu && p.get(rb::kDrumIds[0])==updated[0] &&
                  p.get(rb::kDrumIds[1])==updated[1] && p.get(rb::kDrumIds[3])==updated[3],
                  "A fast left drag should write every crossed pad without toggling them on the way back");
            const auto paintedLoop=waitForLoopEdit(p,beforeBrush);
            check(paintedLoop!=beforeBrush && paintedLoop->take.lane.drumMasks[2]==0xffffu &&
                  p.playedSamples.load()==brushPhase && p.takeCount()==brushTakes,
                  "Painted drums should update the running loop without restarting or saving");
            paintHat(15,8,16,ModifierKeys::rightButtonModifier,true);
            check(unsigned(p.get(rb::kDrumIds[2]))==0x00ffu,"A reverse right drag should erase every crossed pad");
            p.set("lanecount",0);p.set(rb::kDrumIds[2],0xa500);
            paintHat(0,7,8,ModifierKeys::leftButtonModifier,false);
            check(unsigned(p.get(rb::kDrumIds[2]))==0xa5ffu,"8-step paint changed hidden hits or skipped visible pads");
            paintHat(7,0,8,ModifierKeys::rightButtonModifier,false);
            check(unsigned(p.get(rb::kDrumIds[2]))==0xa500u,"8-step erase changed hidden hits");

            p.stop();menu->setSelectedId(31,sendNotificationSync);
            auto mixButton=[&](const char* id) {return dynamic_cast<TextButton*>(ed->findChildWithID(id));};
            auto* ballsMute=mixButton("lane-group-mute");auto* drumsMute=mixButton("drum-group-mute");
            auto* kickSolo=mixButton("drum-row-0-solo");auto* hatMute=mixButton("drum-row-2-mute");
            auto* glassSolo=mixButton("lane-material-0-solo");auto* laneMode=mixButton("mode-lane");
            check(ballsMute && drumsMute && kickSolo && hatMute && glassSolo && laneMode &&
                  ballsMute->isVisible() && drumsMute->isVisible() && kickSolo->isVisible() && !glassSolo->isVisible(),
                  "Drum view should display both group controls and the drum row switches");
            const auto beforeMix=p.params().lane;
            const auto savedTakes=p.takeCount();
            ballsMute->setToggleState(true,sendNotificationSync);drumsMute->setToggleState(true,sendNotificationSync);
            check(p.fire(false),"A muted pattern should still start its clock");ready(p);
            AudioBuffer<float> buffer(2,512);MidiBuffer midi;p.processBlock(buffer,midi);
            const auto silent=p.latest();
            const auto phase=p.playedSamples.load();
            check(silent && silent->take.left.empty() && phase==512 && buffer.getMagnitude(0,512)==0.f,
                  "Muting both groups should run a silent loop");
            drumsMute->setToggleState(false,sendNotificationSync);
            kickSolo->setToggleState(true,sendNotificationSync);hatMute->setToggleState(true,sendNotificationSync);
            const auto kick=waitForLoopEdit(p,silent);
            check(kick && kick->id!=silent->id && kick->take.drumHits>0 && kick->take.drumHits==kick->take.audibleHits &&
                  kick->take.lane.drumMix.soloed==1u && kick->take.lane.drumMix.muted==4u &&
                  p.playedSamples.load()==phase && p.takeCount()==savedTakes,"Drum mixer should update audio at the current beat");
            saveImage(*ed,out.getChildFile("Fun Billiards - Drum Rack Mixer.png"));
            laneMode->onClick();
            check(glassSolo->isVisible() && !kickSolo->isVisible(),"Step Lane should display the material switches");
            ballsMute->setToggleState(false,sendNotificationSync);glassSolo->setToggleState(true,sendNotificationSync);
            const auto material=waitForLoopEdit(p,kick);
            check(material && material->id!=kick->id && material->take.lane.materialMix.soloed==1u &&
                  material->take.lane.steps==beforeMix.steps && material->take.lane.drumMasks==beforeMix.drumMasks,
                  "Material Solo should preserve both groups' programmed steps");
            saveImage(*ed,out.getChildFile("Fun Billiards - Step Lane Mixer.png"));
            const auto mixPreset=p.serialiseLanePreset();
            check(recall.loadLanePreset(mixPreset) && recall.get("glasssolo")==1 &&
                  recall.get("kicksolo")==1 && recall.get("hatmute")==1,"Mixer preset settings did not round-trip");
            auto oldPreset=parseXML(mixPreset);
            for(const auto* id:{"glasssolo","kicksolo","hatmute"}) oldPreset->removeAttribute(id);
            check(recall.loadLanePreset(oldPreset->toString()) && recall.get("glasssolo")==0 &&
                  recall.get("kicksolo")==0 && recall.get("hatmute")==0,"Older presets should default the new mixer switches off");
            MemoryBlock mixState;p.getStateInformation(mixState);
            recall.setStateInformation(mixState.getData(),int(mixState.getSize()));
            check(recall.get("glasssolo")==1 && recall.get("kicksolo")==1 && recall.get("hatmute")==1,
                  "Mixer settings did not survive project reload");
        }
        check(!clipFile.existsAsFile(),"Temporary take not cleaned up");
        if(ctest) check(out.deleteRecursively(),"Could not clean up the smoke test output");
        std::cout<<"PASS: processor, VST-style stereo preview, 1/16 onset, 24-bit WAV parity, import, state, stop, cleanup, wet WAV parity, glitch-state restore, Break controls, four captures, FM parity, Break project restore, exact Fill scheduling, reroll, toys, three called WAVs, Play state, pocket docking, four actual palette WAVs, palette state recall, impact timeline, three reverse WAVs, GUI snapshots, Step Lane UI editing, timing, exact replay, WAVs and recall, dice animation, separate roll behaviour, Swing and per-ball inspector, selective lock and undo, Relay and exact alternate WAV origin, custom source restore, mode rail, input hitboxes, material brush, stop while rendering, control themes and popup selection, six-ball game, stopped host and final scoring, per-step FX and preset round trip, factory menus and layered Drum Rack\n";
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
