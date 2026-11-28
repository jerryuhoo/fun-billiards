// Included in the processor smoke executable with its mocked playhead and render helpers.
void checkLaneWorkflowRegressions() {
    {
        rb::Processor p;Host h;h.ppq=0.;
        p.prepareToPlay(48000.,256);p.setPlayHead(&h);check(p.loadInitLane(),"Host retime init failed");
        p.setLaneDivision(1);p.set("sync",1);
        p.set(rb::kLaneStepIds[0],2);p.set(rb::kLaneStepIds[8],3);
        AudioBuffer<float> buffer(2,256);MidiBuffer midi;
        p.processBlock(buffer,midi);
        check(p.fire(false),"Could not start the synced test loop");ready(p);
        const auto started=p.latest();
        check(started && started->take.laneBpm==120 && started->loopSamples==96000,"Bad initial host loop");
        for(int i=0;i<12;++i) {p.processBlock(buffer,midi);h.ppq+=256./24000.;}
        const auto phase=p.playedSamples.load();
        check(phase>0,"The synced loop never started");
        h.bpm=160.;
        p.processBlock(buffer,midi);h.ppq+=256./18000.;
        const auto changed=waitForLoopEdit(p,started);
        const auto expected=double(phase)*.75+256.;
        check(changed && changed!=started && changed->take.laneBpm==160 && changed->loopSamples==72000 &&
              std::abs(double(p.playedSamples.load())-expected)<=1. && p.playedSamples.load()>=0,
              "Host tempo must retime the running loop without restarting or losing beat phase");
        check(std::abs(changed->take.scene.hits[1].t-.75)<1.e-8,"The next ball did not move to the live host grid");
        h.bpm=100.; // Save before the async replacement has a chance to publish.
        p.processBlock(buffer,midi);
        const auto atNewTempo=saveLaneTake(p);
        check(atNewTempo.sourceClip!=changed->id && std::abs(atNewTempo.seconds-2.4)<.01,
              "Save Take reused stale audio after an unrendered host tempo change");
    }
    {
        rb::Processor p;p.prepareToPlay(48000.,256);check(p.loadInitLane(),"Save revision init failed");
        p.set("sync",0);p.set(rb::kLaneStepIds[0],2);
        check(p.fire(false),"Could not start the capture test loop");ready(p);
        AudioBuffer<float> buffer(2,256);MidiBuffer midi;p.processBlock(buffer,midi);
        const auto single=p.latest();
        check(single && single->take.audibleHits==1,"The capture fixture needs one hit");
        p.set(rb::kLaneRhythmIds[0],1);
        const auto capture=saveLaneTake(p);
        check(capture.hits==3 && capture.sourceClip!=single->id && p.playedSamples.load()>=0,
              "Immediately saving a triplet must write the edited take without restarting playback");
        p.set("lanemute",1);
        check(p.saveLane(),"Could not request the newly muted capture");ready(p);
        check(p.takeCount()==1,"Immediately saving a muted pattern must not append the old audible loop");
    }
    {
        rb::Processor p;p.prepareToPlay(48000.,256);check(p.loadInitLane(),"Break mixer init failed");
        p.set("sync",0);p.set("balls",12);p.set("lanehandoff",1);p.set("lanebreakend",16);
        for(int i=0;i<rb::rackBallLimit;++i) p.set(rb::kRackBallMaterialIds[i],1);
        p.set("glassmute",1);
        check(p.fire(false,1234),"Could not start the Break mixer test");ready(p);
        AudioBuffer<float> buffer(2,256);MidiBuffer midi;p.processBlock(buffer,midi);
        const auto printed=p.latest();
        check(printed && printed->take.audibleHits>0,"Material mute was incorrectly baked into the new Break");
        p.set("glassmute",0);
        const auto unmuted=waitForLoopEdit(p,printed);
        check(unmuted && unmuted!=printed && printed->take.left==unmuted->take.left &&
              printed->take.right==unmuted->take.right,"A material mute must not change the printed Break");
        p.set("glasssolo",1);
        const auto rowSolo=waitForLoopEdit(p,unmuted);
        check(rowSolo && rowSolo!=unmuted && rowSolo->take.audibleHits==0 && rowSolo->take.breakAt<0.,
              "Material solo must isolate the live row");
        p.set("lanesolo",1);
        const auto groupSolo=waitForLoopEdit(p,rowSolo);
        check(groupSolo && groupSolo!=rowSolo && groupSolo->take.left==printed->take.left,
              "Balls group solo must bring back the same Break");
        p.set("lanemute",1);
        const auto groupMute=waitForLoopEdit(p,groupSolo);
        check(groupMute && groupMute!=groupSolo && groupMute->take.audibleHits==0,
              "Balls group mute must silence Break");
    }
}
