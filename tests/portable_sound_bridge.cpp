#include "../port/audio.hpp"
#include "../port/audio_abi.hpp"
#include "../platform/compat/scheduler.hpp"
#include <winrecomp/process.hpp>
#include <winrecomp/win32_state.hpp>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#define CHECK(x) do{if(!(x))throw std::runtime_error(std::string("check failed: ")+#x);}while(false)
using namespace wr;
struct Counts {unsigned opens{},closes{},renders{};};
class MemoryOutput final:public wa2::platform::AudioOutput {
    wa2::audio::Mixer& mixer_;std::shared_ptr<Counts> counts_;bool open_{};
public:
    MemoryOutput(wa2::audio::Mixer& mixer,std::shared_ptr<Counts> counts):mixer_(mixer),counts_(std::move(counts)){}
    bool open(const std::string&) override{if(!open_){open_=true;++counts_->opens;}return true;}
    std::vector<std::string> devices() override{return {"Synthetic memory output"};}
    void close() override{if(open_){open_=false;++counts_->closes;}}
    void pause(bool) override{}
    wa2::platform::AudioStatus status() const override{return {48000,512,counts_->renders,0,0,"synthetic-memory",""};}
    std::vector<float> render(unsigned frames){CHECK(open_ && frames<=48000);std::vector<float> samples(frames*2);mixer_.render(samples,48000);++counts_->renders;return samples;}
};
Image fixture_image(){Image value;value.base=0x400000;value.size=0x10000;value.entry=0x401000;value.headers_size=4096;value.bytes.resize(8192);value.sections={{".text",4096,4096,4096,4096,0x60000020}};return value;}
void same_samples(std::span<const float> samples,std::initializer_list<int> expected){CHECK(samples.size()==expected.size()*2);unsigned n{};for(auto value:expected){const auto sample=float(value)/32768;CHECK(std::abs(samples[n++]-sample)<0.000001f && std::abs(samples[n++]-sample)<0.000001f);}}

// Call the installed COM method with the return address that the static caller
// puts on its stack. The fixture only dispatches the host API.
static U32 sound_call(Process& p,U32 object,U32 slot,U32 caller,std::initializer_list<U32> args){
    const auto saved=p.cpu;
    for(auto it=std::rbegin(args);it!=std::rend(args);++it)push(p.cpu,p.memory,*it);
    push(p.cpu,p.memory,object);push(p.cpu,p.memory,caller);
    p.cpu.eip=p.memory.load(p.memory.load(object,32)+4*slot,32);
    CHECK(p.dispatch_api() && p.cpu.eip==caller && p.cpu.r[ESP]==saved.r[ESP]);
    const auto result=p.cpu.r[EAX];p.cpu=saved;return result;
}

static void meter_during_refill(Process& p,MemoryOutput& output,U32 device,U32 descriptor,U32 work,U32 meter_pc){
    constexpr U32 frames=48000,half=frames*2; // mono signed-16, one second per half
    auto& m=p.memory;
    m.store(descriptor+8,half*2,32);
    CHECK(sound_call(p,device,3,0,{descriptor,work+4,0})==0);
    const U32 buffer=m.load(work+4,32);
    const auto lock=[&](U32 caller,U32 at,U32 bytes,U32 row){
        return sound_call(p,buffer,11,caller,{at,bytes,row,row+4,row+8,row+12,0});
    };
    const auto unlock=[&](U32 row){
        return sound_call(p,buffer,19,0,{m.load(row,32),m.load(row+4,32),m.load(row+8,32),m.load(row+12,32)});
    };
    const auto stage=[&](U32 row,unsigned second){
        std::vector<std::uint8_t> bytes(half);
        for(U32 n=0;n<frames;++n){
            const unsigned sample=second*4096+n%4096;
            bytes[2*n]=std::uint8_t(sample);bytes[2*n+1]=std::uint8_t(sample>>8);
        }
        CHECK(m.load(row+4,32)==half);m.copy_in(m.load(row,32),bytes);
    };
    const auto play_second=[&](unsigned second){
        const auto samples=output.render(frames);
        for(U32 n=0;n<frames;++n){
            const float expected=float(second*4096+n%4096)/32768.f;
            if(samples[2*n]!=expected || samples[2*n+1]!=expected)
                throw std::runtime_error("second "+std::to_string(second)+", frame "+std::to_string(n)+
                    ": expected PCM "+std::to_string(int(expected*32768))+", got "+std::to_string(int(samples[2*n]*32768)));
        }
    };
    const U32 writer=work+256,meter=work+288;
    CHECK(lock(0,0,half,writer)==0);stage(writer,1);CHECK(unlock(writer)==0);
    CHECK(lock(0,half,half,writer)==0);stage(writer,2);CHECK(unlock(writer)==0);
    CHECK(sound_call(p,buffer,12,0,{0,0,1})==0);play_second(1);

    // The meter's 1 KiB read straddles the end of the ring. Keep it open
    // while the worker publishes new music at the start of that same ring.
    CHECK(lock(meter_pc,2*half-512,1024,meter)==0);
    CHECK(m.load(meter+4,32)==512 && m.load(meter+12,32)==512);
    const U32 snapshot_tail=m.load(meter+8,32);
    CHECK(m.load(snapshot_tail,16)==4096);
    p.state().current_thread_id=2;
    // The source worker consumes its notification even when Lock fails.
    if(lock(0,0,half,writer)==0){stage(writer,3);CHECK(unlock(writer)==0);}
    p.state().current_thread_id=1;
    CHECK(m.load(snapshot_tail,16)==4096 && unlock(meter)==0);
    play_second(2);play_second(3);

    // The reverse ordering must also work. The meter sees committed samples
    // while the next half is still being decoded in the writer's staging.
    p.state().current_thread_id=2;
    CHECK(lock(0,half,half,writer)==0);stage(writer,4);
    p.state().current_thread_id=1;
    CHECK(lock(meter_pc,half,1024,meter)==0);
    CHECK(m.load(m.load(meter,32),16)==8192);
    CHECK(sound_call(p,buffer,19,0,{m.load(meter,32),1025,0,0})==audio_abi::invalid_parameter);
    CHECK(unlock(meter)==0);
    // Unrelated callers with the same size retain normal writable-lock rules.
    CHECK(lock(meter_pc+1,half,1024,meter)==audio_abi::invalid_call);
    const auto identity=p.input_sha256;
    p.input_sha256.clear();
    CHECK(lock(meter_pc,half,1024,meter)==audio_abi::invalid_call);
    p.input_sha256=identity;
    p.state().current_thread_id=2;
    CHECK(unlock(writer)==0);
    p.state().current_thread_id=1;
    play_second(4);
    CHECK(sound_call(p,buffer,2,0,{})==0);
}
int main(int argc,char** argv){try{
    CHECK(argc==2);unsigned checked{};
    for(bool linear:{false,true}){auto counts=std::make_shared<Counts>();{
        ProcessOptions options;options.prefer_linear_memory=linear;Process p(FunctionExecutor{[](Cpu&,Memory&){return false;}},options);
        wa2::platform::compat::install_scheduler(p);MemoryOutput* output{};
        install_wa2_audio(p,[&](wa2::audio::Mixer& mixer){auto result=std::make_unique<MemoryOutput>(mixer,counts);output=result.get();return result;});p.load(fixture_image());
        const auto work=p.allocate_bytes(4096);auto& m=p.memory;
        auto kernel=[&](const char* name,std::initializer_list<U32> args){const auto target=p.resolve("kernel32.dll",name);CHECK(target);return p.callback(target,{args.begin(),args.size()});};
        auto method=[&](U32 object,unsigned slot,std::initializer_list<U32> args){std::vector<U32> parameters{object};parameters.insert(parameters.end(),args.begin(),args.end());const auto target=m.load(m.load(object,32)+slot*4,32);return p.callback(target,parameters);};
        CHECK(p.callback(p.resolve("dsound.dll","#11"),std::array<U32,3>{0,work,0})==0 && counts->opens==1);const auto device=m.load(work,32);CHECK(device);
        const auto format=work+128,descriptor=work+64;
        for(auto [offset,value,bits]:{std::tuple{0u,1u,16u},{2u,1u,16u},{4u,48000u,32u},{8u,96000u,32u},{12u,2u,16u},{14u,16u,16u},{16u,0u,16u}})m.store(format+offset,value,bits);
        m.store(descriptor,36,32);m.store(descriptor+4,0x1e0,32);m.store(descriptor+8,16,32);m.store(descriptor+16,format,32);
        CHECK(method(device,3,{descriptor,work+4,0})==0);const auto buffer=m.load(work+4,32);CHECK(buffer);
        auto upload=[&](unsigned offset,std::initializer_list<int> values){const auto size=U32(values.size()*2);
            CHECK(method(buffer,11,{offset,size,work+256,work+260,work+264,work+268,0})==0);
            const auto first=m.load(work+256,32),first_bytes=m.load(work+260,32),second=m.load(work+264,32),second_bytes=m.load(work+268,32);CHECK(first_bytes+second_bytes==size);
            unsigned index{};for(auto sample:values){const auto at=index*2;const auto destination=at<first_bytes?first+at:second+at-first_bytes;m.store(destination,U32(sample)&65535,16);++index;}
            CHECK(method(buffer,19,{first,first_bytes,second,second_bytes})==0);
        };
        upload(0,{1000,2000,3000,4000,5000,6000,7000,8000});
        const auto event=kernel("CreateEventA",{0,0,0,0}),stopped=kernel("CreateEventA",{0,0,0,0});CHECK(event && stopped);
        const auto guid=audio_abi::notify;m.copy_in(work+320,{reinterpret_cast<const std::uint8_t*>(&guid),sizeof(guid)});
        CHECK(method(buffer,0,{work+320,work+8})==0);const auto notify=m.load(work+8,32);CHECK(notify);
        m.store(work+352,6,32);m.store(work+356,event,32);m.store(work+360,0xffffffff,32);m.store(work+364,stopped,32);CHECK(method(notify,3,{2,work+352})==0);
        CHECK(method(buffer,12,{0,0,1})==0);same_samples(output->render(4),{1000,2000,3000,4000});
        CHECK(method(buffer,4,{work+384,work+388})==0 && m.load(work+384,32)==8);CHECK(kernel("WaitForSingleObject",{event,0})==0);
        // Reissuing Play and replacing the next streaming half must retain
        // the playback cursor. This caught the old short-segment BGM repeat.
        upload(8,{9000,10000,11000,12000});CHECK(method(buffer,12,{0,0,1})==0);same_samples(output->render(4),{9000,10000,11000,12000});
        same_samples(output->render(8),{1000,2000,3000,4000,9000,10000,11000,12000});
        upload(12,{13000,14000,15000,16000});CHECK(method(buffer,13,{12})==0);same_samples(output->render(4),{13000,14000,15000,16000});
        CHECK(method(buffer,18,{})==0 && kernel("WaitForSingleObject",{stopped,0})==0);
        CHECK(method(device,5,{buffer,work+12})==0);const auto duplicate=m.load(work+12,32);CHECK(duplicate);
        CHECK(method(duplicate,12,{0,0,1})==0);same_samples(output->render(2),{15000,16000});CHECK(method(duplicate,2,{})==0);
        CHECK(method(buffer,2,{})==0 && method(notify,2,{})==0);
        for(const auto& [identity,meter_pc]:{
                std::pair{"246a263b965147a274fa59cdd7a72f6be10ba063d8cf4e61e74baefb56f29327",0x46088bu},
                std::pair{"1a93d3126a90c68d07c0f79ec19e3b282b3084538e1f92c3456525ba93103ae1",0x4602f0u},
                std::pair{"849fd5e414a0ee2b34cec65aba4981c6101f9a59d57b6299c832ae77080b9736",0x4602f0u}}){
            p.input_sha256=identity;meter_during_refill(p,*output,device,descriptor,work,meter_pc);
        }
        CHECK(method(device,2,{})==0);
        CHECK(kernel("CloseHandle",{event})==1 && kernel("CloseHandle",{stopped})==1);
        const auto report=p.state().reports.at("directsound")();CHECK(report.find("\"mixer_live_buffers\":0")!=report.npos && report.find("\"staging_bytes\":0")!=report.npos && report.find("\"live_objects\":0")!=report.npos);
        CHECK(report.find("\"meter_reads\":6,")!=report.npos && report.find("\"meter_refill_overlaps\":6,")!=report.npos);
        CHECK(counts->opens==1 && counts->renders==17 && p.executed_instructions==0);++checked;
    }CHECK(counts->closes==1);}
    std::ofstream report(argv[1]);report<<"{\"schema\":\"wa2.shared-sound-bridge.v1\",\"memory_backends\":"<<checked<<",\"meter_refill_profiles\":3,\"meter_refill_frames\":"<<checked*3*4*48000<<",\"streaming_halves_and_repeated_play\":true,\"wrapped_upload_and_duplicate_storage\":true,\"portable_event_notifications\":true,\"buffers_and_staging_released\":true,\"audio_hardware_opened\":false,\"sdl_dummy_device_opened\":false,\"instruction_step_calls\":0,\"source_executable_opened\":false,\"screen_access\":false,\"game_launched\":false,\"passed\":true}\n";
    std::cout<<"PASS shared sound bridge: exact PCM across concurrent meter reads and streaming refills in all three profiles.\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
