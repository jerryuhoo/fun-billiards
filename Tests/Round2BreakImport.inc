// Include after the smoke test's check(), ready() and saveLaneTake() helpers.
static void verifyRound2BreakImport() {
    rb::Processor p;
    p.prepareToPlay(8000.,256);
    check(p.loadInitLane(),"Async Break fixture could not initialise a lane");
    p.set("sync",0);p.set("bpm",40);p.setLaneStepCount(4);p.setLaneDivision(16); // dotted whole notes
    p.set(rb::kLaneStepIds[0],1);p.set(rb::kLaneStepIds[3],3);
    const auto first=saveLaneTake(p);
    p.set(rb::kLaneStepIds[0],3);p.set(rb::kLaneStepIds[3],4);
    const auto second=saveLaneTake(p);
    check(first.seconds>30. && second.seconds>30.,"Expected long async Break fixtures");
    const auto drain=[&](const auto& complete,const char* error) {
        for(int i=0;i<500;++i) {
            Thread::sleep(10);Timer::callPendingTimersSynchronously();
            if(complete()) return;
        }
        check(false,error);
    };
    auto editor=std::unique_ptr<AudioProcessorEditor>(p.createEditor());
    const auto openBreak=[&](AudioProcessorEditor& ed) {
        auto* tab=dynamic_cast<TextButton*>(ed.findChildWithID("lane-break-tab"));
        auto* chooser=dynamic_cast<ComboBox*>(ed.findChildWithID("lane-break-source"));
        check(tab && chooser,"Async Break source controls missing");
        tab->onClick();
        return chooser;
    };
    auto* chooser=openBreak(*editor);
    auto* save=editor->findChildWithID("save-lane-preset");
    chooser->setSelectedId(100+first.id,sendNotificationSync);
    check(!p.breakTakeAudio() && chooser->getSelectedId()==100+first.id && save && !save->isEnabled(),
          "Chooser must return before committing Break audio and advertise the pending choice");
    drain([&]{return p.breakTakeSelection().first==first.id;},"Async Break selection timed out");
    auto previous=p.breakTakeAudio();
    auto wave=p.breakTakeWaveform();
    check(previous && wave.seconds>30. &&
          wave.peaks==rb::measureBreakWave(previous->left,previous->right,0,previous->rate).peaks &&
          p.params().lane.handoff==3 && p.params().lane.breakEnd==4 && save->isEnabled(),
          "Async Break must publish its precalculated waveform and preserve default range behavior");
    const auto saved=p.serialiseLanePreset();

    chooser->setSelectedId(100+second.id,sendNotificationSync);
    check(p.breakTakeAudio()==previous,"Pending import must keep the previous Break audio in use");
    chooser->setSelectedId(1,sendNotificationSync);
    check(!p.breakTakeAudio(),"Choosing Random while loading must cancel the pending Take immediately");
    check(p.loadLanePreset(saved),"Could not restore preset after cancelling async Break");
    Timer::callPendingTimersSynchronously();
    previous=p.breakTakeAudio();
    check(previous && p.breakTakeWaveform().peaks==wave.peaks && p.breakTakeSelection().first==0,
          "Restoring the preset must recover the stored waveform without changing its selected identity");

    chooser->setSelectedId(100+second.id,sendNotificationSync);
    check(p.loadInitLane(),"Could not load Init while a Break import was pending");
    drain([&]{return chooser->getSelectedId()==1;},"A newer preset did not supersede the choice in the Editor");
    check(!p.breakTakeAudio(),"Old import overrode a newer preset");

    chooser->setSelectedId(100+second.id,sendNotificationSync);
    editor.reset(); // Do not pump the message thread until the owning Editor is gone.
    editor.reset(p.createEditor());chooser=openBreak(*editor);
    drain([&]{return chooser->getSelectedId()==1;},"Reopened Editor showed a closed window's pending Break");
    check(!p.breakTakeAudio(),"A closed Editor's pending Take was committed");

    check(p.setBreakTake(first.id),"Cannot install stable selection for async failure test");
    previous=p.breakTakeAudio();
    check(second.exportFile(true).deleteFile(),"Could not remove the temporary async error fixture");
    chooser->setSelectedId(100+second.id,sendNotificationSync);
    drain([&]{return p.errorText().contains("Could not read the selected Break Take");},"Missing async WAV error was not shown");
    check(p.breakTakeAudio()==previous && chooser->getSelectedId()==100+first.id,
          "A failed async load must restore the previous selection and leave its audio intact");
}
