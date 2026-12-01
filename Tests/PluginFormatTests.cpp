#if JUCE_MODULE_AVAILABLE_juce_audio_processors_headless
 #include <juce_audio_processors_headless/juce_audio_processors_headless.h>
 using Vst3HostFormat=juce::VST3PluginFormatHeadless;
#else
 #include <juce_audio_processors/juce_audio_processors.h>
 using Vst3HostFormat=juce::VST3PluginFormat;
#endif
#if JUCE_MAC
 #include <AudioToolbox/AudioToolbox.h>
#endif
#if RB_TEST_CLAP
 #include <clap/clap.h>
#endif
#include <array>
#include <cstdlib>
#include <iostream>
#include <thread>

namespace {
void require(bool ok,const juce::String& message) {
    if(!ok) {std::cerr<<message<<std::endl;std::exit(1);}
}

void testVst3(const juce::String& bundle,const juce::String& version) {
    Vst3HostFormat format;
    juce::OwnedArray<juce::PluginDescription> descriptions;
    format.findAllTypesForFile(descriptions,bundle);
    require(descriptions.size()==1,"Expected one instrument in the built VST3 bundle");
    const auto& desc=*descriptions[0];
    require(desc.name=="Fun Billiards" && desc.manufacturerName=="Blue Wings Music" &&
            desc.isInstrument && desc.version==version,"Incorrect VST3 identity or version");
    juce::String error;
    auto instance=format.createInstanceFromDescription(desc,48000.,128,error);
    require(instance!=nullptr,"Could not instantiate built VST3: "+error);
    require(instance->getTotalNumInputChannels()==0 && instance->getTotalNumOutputChannels()==2,
            "VST3 must expose a stereo instrument output");
    instance->prepareToPlay(48000.,128);
    juce::MemoryBlock state;
    instance->getStateInformation(state);
    require(!state.isEmpty(),"VST3 did not save its state");
    juce::AudioProcessorParameter* force=nullptr;
    for(auto* param:instance->getParameters()) if(param->getName(64)=="Force") force=param;
    require(force!=nullptr,"No Force parameter in built VST3");
    const auto initial=force->getValue();
    const auto changed=initial>.5f?0.f:1.f;
    force->setValueNotifyingHost(changed);
    juce::AudioBuffer<float> audio(2,128);
    for(int ch=0;ch<2;++ch) std::fill_n(audio.getWritePointer(ch),128,.25f);
    juce::MidiBuffer midi;
    instance->processBlock(audio,midi);
    require(audio.getMagnitude(0,128)==0.f && std::abs(force->getValue()-changed)<1.e-5f,
            "VST3 did not process the silent block and parameter edit");
    instance->setStateInformation(state.getData(),int(state.getSize()));
    require(std::abs(force->getValue()-initial)<1.e-5f,"VST3 lost the saved Force value");
    instance->releaseResources();
}

#if JUCE_MAC
void testAudioUnit(const juce::String& path,const juce::String& version) {
    auto url=CFURLCreateFromFileSystemRepresentation(nullptr,reinterpret_cast<const UInt8*>(path.toRawUTF8()),
                                                      CFIndex(path.getNumBytesAsUTF8()),true);
    auto bundle=CFBundleCreate(nullptr,url);
    CFRelease(url);
    require(bundle && CFBundleLoadExecutable(bundle),"Could not load the built AU bundle");
    auto components=static_cast<CFArrayRef>(CFBundleGetValueForInfoDictionaryKey(bundle,CFSTR("AudioComponents")));
    require(components && CFArrayGetCount(components)==1,"Missing AU component description");
    auto info=static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(components,0));
    const auto field=[&](CFStringRef key){
        return juce::String::fromCFString(static_cast<CFStringRef>(CFDictionaryGetValue(info,key)));
    };
    auto bundleVersion=static_cast<CFStringRef>(CFBundleGetValueForInfoDictionaryKey(bundle,CFSTR("CFBundleShortVersionString")));
    require(field(CFSTR("type"))=="aumu" && field(CFSTR("subtype"))=="RcFl" && field(CFSTR("manufacturer"))=="RcLb" &&
            juce::String::fromCFString(bundleVersion)==version,"Incorrect AU identity or bundle version");
    auto factoryName=static_cast<CFStringRef>(CFDictionaryGetValue(info,CFSTR("factoryFunction")));
    require(factoryName!=nullptr,"Missing AU factory name");
    auto factory=reinterpret_cast<AudioComponentFactoryFunction>(CFBundleGetFunctionPointerForName(bundle,factoryName));
    require(factory!=nullptr,"Missing exported AU factory");
    AudioComponentDescription desc{kAudioUnitType_MusicDevice,juce::ByteOrder::bigEndianInt("RcFl"),
                                   juce::ByteOrder::bigEndianInt("RcLb"),0,0};
    // Register the loaded factory in this process and retain its handle. No installed AU is scanned.
    auto component=AudioComponentRegister(&desc,CFSTR("Fun Billiards test"),0,factory);
    AudioUnit unit=nullptr;
    require(component && AudioComponentInstanceNew(component,&unit)==noErr,"Could not instantiate built AU");
    AudioStreamBasicDescription format{48000.,kAudioFormatLinearPCM,
        kAudioFormatFlagsNativeFloatPacked|kAudioFormatFlagIsNonInterleaved,4,1,4,2,32,0};
    require(AudioUnitSetProperty(unit,kAudioUnitProperty_StreamFormat,kAudioUnitScope_Output,0,&format,sizeof(format))==noErr &&
            AudioUnitInitialize(unit)==noErr,"AU could not initialise a 48 kHz stereo output");
    std::array<float,128> left,right;left.fill(.25f);right.fill(.25f);
    struct {UInt32 count;AudioBuffer channels[2];} buffers{2,{{1,sizeof(left),left.data()},{1,sizeof(right),right.data()}}};
    AudioTimeStamp time{};time.mFlags=kAudioTimeStampSampleTimeValid;
    AudioUnitRenderActionFlags flags=0;
    require(AudioUnitRender(unit,&flags,&time,0,128,reinterpret_cast<AudioBufferList*>(&buffers))==noErr &&
            left==std::array<float,128>{} && right==left,"Built AU did not render silence when idle");
    CFPropertyListRef state=nullptr;
    UInt32 size=sizeof(state);
    require(AudioUnitGetProperty(unit,kAudioUnitProperty_ClassInfo,kAudioUnitScope_Global,0,&state,&size)==noErr && state,
            "Built AU did not return its state");
    require(AudioUnitSetProperty(unit,kAudioUnitProperty_ClassInfo,kAudioUnitScope_Global,0,&state,size)==noErr,
            "Built AU could not restore its state");
    CFRelease(state);
    AudioUnitUninitialize(unit);
    AudioComponentInstanceDispose(unit);
    CFRelease(bundle);
}
#endif

#if RB_TEST_CLAP
void testClap(const juce::String& path,const juce::String& version,const juce::String& binary) {
    juce::DynamicLibrary library(binary);
    const auto* entry=static_cast<const clap_plugin_entry_t*>(library.getFunction("clap_entry"));
    require(entry && clap_version_is_compatible(entry->clap_version) && entry->init(path.toRawUTF8()),
            "Could not load the built CLAP plug-in");
    const auto* factory=static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    require(factory && factory->get_plugin_count(factory)==1,"Expected one CLAP instrument");
    const auto* desc=factory->get_plugin_descriptor(factory,0);
    require(desc && juce::String(desc->id)=="audio.ricochetlab.ricochetfill" && juce::String(desc->name)=="Fun Billiards" &&
            juce::String(desc->vendor)=="Blue Wings Music" && juce::String(desc->version)==version,"Incorrect CLAP descriptor");
    std::atomic<bool> callback{false};
    const auto noop=[](const clap_host_t*) {};
    const clap_host_t host{CLAP_VERSION,&callback,"Format test","Blue Wings Music","","1",
        [](const clap_host_t*,const char*)->const void* {return nullptr;},noop,noop,
        [](const clap_host_t* h){static_cast<std::atomic<bool>*>(h->host_data)->store(true);}};
    const auto* plugin=factory->create_plugin(factory,&host,desc->id);
    require(plugin && plugin->init(plugin),"Could not instantiate CLAP");
    const auto* ports=static_cast<const clap_plugin_audio_ports_t*>(plugin->get_extension(plugin,CLAP_EXT_AUDIO_PORTS));
    clap_audio_port_info_t output{};
    require(ports && ports->count(plugin,true)==0 && ports->count(plugin,false)==1 &&
            ports->get(plugin,0,false,&output) && output.channel_count==2,"CLAP must expose a stereo instrument output");
    const auto* state=static_cast<const clap_plugin_state_t*>(plugin->get_extension(plugin,CLAP_EXT_STATE));
    juce::MemoryOutputStream saved;
    const clap_ostream_t writer{&saved,[](const clap_ostream_t* s,const void* data,uint64_t size)->int64_t {
        const auto n=size_t(std::min(uint64_t(512),size));
        return static_cast<juce::MemoryOutputStream*>(s->ctx)->write(data,n)?int64_t(n):-1;
    }};
    require(state && state->save(plugin,&writer) && saved.getDataSize()>0,"CLAP did not save its state");
    const auto* params=static_cast<const clap_plugin_params_t*>(plugin->get_extension(plugin,CLAP_EXT_PARAMS));
    clap_param_info_t force{};
    require(params,"CLAP parameter extension missing");
    bool found=false;
    for(uint32_t i=0;i<params->count(plugin);++i)
        if(params->get_info(plugin,i,&force) && juce::String(force.name)=="Force") {found=true;break;}
    double initial=0.,actual=0.;
    require(found && params->get_value(plugin,force.id,&initial),"CLAP Force parameter missing");
    clap_event_param_value_t change{};
    change.header={sizeof(change),0,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_PARAM_VALUE,0};
    change.param_id=force.id;change.cookie=force.cookie;
    change.note_id=change.port_index=change.channel=change.key=-1;
    change.value=initial==force.max_value?force.min_value:force.max_value;
    clap_input_events_t input{&change.header,[](const clap_input_events_t* list)->uint32_t{return list->ctx?1u:0u;},
        [](const clap_input_events_t* list,uint32_t i)->const clap_event_header_t* {
            return i==0?static_cast<const clap_event_header_t*>(list->ctx):nullptr;
        }};
    const clap_output_events_t events{nullptr,[](const clap_output_events_t*,const clap_event_header_t*){return true;}};
    params->flush(plugin,&input,&events);
    require(params->get_value(plugin,force.id,&actual) && std::abs(actual-change.value)<1.e-5,"CLAP missed the parameter edit");
    input.ctx=nullptr;
    juce::MemoryInputStream source(saved.getData(),saved.getDataSize(),false);
    const clap_istream_t reader{&source,[](const clap_istream_t* s,void* data,uint64_t size)->int64_t {
        return static_cast<juce::MemoryInputStream*>(s->ctx)->read(data,int(std::min(uint64_t(512),size)));
    }};
    require(state->load(plugin,&reader) && source.isExhausted() && params->get_value(plugin,force.id,&actual) &&
            std::abs(actual-initial)<1.e-5,"CLAP failed to restore the saved parameter");
    require(plugin->activate(plugin,48000.,1,128),"CLAP activation failed");
    std::thread audioThread([&] {
        std::array<float,128> left,right;left.fill(.25f);right.fill(.25f);
        float* channels[]{left.data(),right.data()};
        clap_audio_buffer_t bus{channels,nullptr,2,0,0};
        const clap_process_t process{0,128,nullptr,nullptr,&bus,0,1,&input,&events};
        require(plugin->start_processing(plugin) && plugin->process(plugin,&process)!=CLAP_PROCESS_ERROR &&
                left==std::array<float,128>{} && right==left,"CLAP failed to process a silent stereo block");
        plugin->stop_processing(plugin);
    });
    audioThread.join();
    if(callback) plugin->on_main_thread(plugin);
    plugin->deactivate(plugin);
    plugin->destroy(plugin);
    entry->deinit();
}
#endif
} // namespace

int main(int argc,char** argv) {
    require(argc>=4,"Usage: format-test format plug-in-path version [binary]");
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String format=argv[1];
    if(format=="VST3") testVst3(argv[2],argv[3]);
#if JUCE_MAC
    else if(format=="AU") testAudioUnit(argv[2],argv[3]);
#endif
#if RB_TEST_CLAP
    else if(format=="CLAP" && argc==5) testClap(argv[2],argv[3],argv[4]);
#endif
    else require(false,"Unsupported format test");
    std::cout<<format<<" host check passed\n";
}
