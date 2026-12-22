// SPDX-License-Identifier: GPL-2.0-or-later
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <evntrace.h>
#include <evntcons.h>
#include <cwctype>
#include <string>
#include <thread>
#include "usb_match.h"

static const GUID ucx={0x36da592d,0xe43a,0x4e28,{0xaf,0x6f,0x4b,0xc5,0x7c,0x5a,0x11,0xe8}};
static std::vector<timing::Transfer> events;
static uint32_t overrun=0,received=0;
static int64_t now(){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
static void WINAPI event_callback(PEVENT_RECORD rec){
    const auto& h=rec->EventHeader;
    if(h.ProviderId!=ucx || h.EventDescriptor.Id!=27 || h.EventDescriptor.Version>1 ||
        (h.Flags&EVENT_HEADER_FLAG_32_BIT_HEADER) || !(h.EventDescriptor.Keyword&64)) return;
    received++;
    timing::Transfer e{};
    if(!timing::decode(static_cast<uint8_t*>(rec->UserData),rec->UserDataLength,h.TimeStamp.QuadPart,e)) return;
    if(events.size()>=131072){overrun++;return;}
    events.push_back(e);
}
static bool send_value(HANDLE pipe,uint32_t value){
    DWORD n=0;
    return WriteFile(pipe,&value,sizeof(value),&n,nullptr) && n==sizeof(value);
}
static bool expect(HANDLE pipe,char value,ULONGLONG deadline){
    while(GetTickCount64()<deadline) {
        DWORD avail=0;
        if(!PeekNamedPipe(pipe,nullptr,0,nullptr,&avail,nullptr))return false;
        if(avail) {
            char v=0; DWORD n=0;
            return ReadFile(pipe,&v,1,&n,nullptr) && n==1 && v==value;
        }
        Sleep(5);
    }
    return false;
}

struct Session {
    struct { EVENT_TRACE_PROPERTIES p; wchar_t name[128]; } props{};
    TRACEHANDLE writer=0;
    TRACEHANDLE reader=INVALID_PROCESSTRACE_HANDLE;
    std::thread worker;
    ULONG read_status=0,stop_status=0;
    ULONG start(const std::wstring& name) {
        auto& p=props.p;
        p.Wnode.BufferSize=sizeof(props);
        p.Wnode.Flags=WNODE_FLAG_TRACED_GUID;
        p.Wnode.ClientContext=1; // original QPC ticks
        p.LogFileMode=EVENT_TRACE_REAL_TIME_MODE;
        p.BufferSize=64; p.MinimumBuffers=8; p.MaximumBuffers=64; p.FlushTimer=1;
        p.LoggerNameOffset=sizeof(p);
        ULONG rc=StartTraceW(&writer,name.c_str(),&p);
        if(rc){writer=0;return rc;}
        EVENT_TRACE_LOGFILEW file{};
        file.LoggerName=const_cast<LPWSTR>(name.c_str());
        file.ProcessTraceMode=PROCESS_TRACE_MODE_EVENT_RECORD|PROCESS_TRACE_MODE_RAW_TIMESTAMP|PROCESS_TRACE_MODE_REAL_TIME;
        file.EventRecordCallback=event_callback;
        reader=OpenTraceW(&file);
        if(reader==INVALID_PROCESSTRACE_HANDLE)return GetLastError();
        worker=std::thread([this](){ read_status=ProcessTrace(&reader,1,nullptr,nullptr); });
        // Only transfer headers. Never enable partial/full bus data.
        return EnableTraceEx2(writer,&ucx,EVENT_CONTROL_CODE_ENABLE_PROVIDER,
            TRACE_LEVEL_INFORMATION,0x40,0x40,2000,nullptr);
    }
    void stop() {
        if(writer){
            stop_status=ControlTraceW(writer,nullptr,&props.p,EVENT_TRACE_CONTROL_STOP);
            writer=0;
        }
        if(reader!=INVALID_PROCESSTRACE_HANDLE) {
            if(stop_status==ERROR_SUCCESS && worker.joinable())worker.join();
            CloseTrace(reader); reader=INVALID_PROCESSTRACE_HANDLE;
            if(worker.joinable())worker.join();
        }
    }
    ~Session(){stop();}
};
static int run(HANDLE pipe,const std::wstring& name) {
    events.reserve(131072);
    Session session;
    ULONG rc=session.start(name);
    if(!send_value(pipe,rc) || rc)return 2;
    auto deadline=GetTickCount64()+60000;
    if(!expect(pipe,'B',deadline))return 3;
    auto begin=now();
    if(!send_value(pipe,1) || !expect(pipe,'E',deadline))return 4;
    auto end=now();
    if(!send_value(pipe,2) || !expect(pipe,'F',deadline))return 5;
    session.stop();
    auto m=timing::select(events,begin,end);
    const auto& p=session.props.p;
    uint32_t lost=p.EventsLost+p.RealTimeBuffersLost+overrun;
    if(session.stop_status || session.read_status)lost++;
    if(m.candidates!=1 || m.pipes!=1 || lost || m.ticks.size()>512)m.ticks.clear();
    for(uint32_t v:{received,lost,m.candidates,m.pipes,m.sent,m.replies,(uint32_t)m.ticks.size()})
        if(!send_value(pipe,v))return 6;
    for(auto v:m.ticks) {
        DWORD n=0;
        if(!WriteFile(pipe,&v,sizeof(v),&n,nullptr) || n!=sizeof(v))return 7;
    }
    return 0;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR arg,int) {
    if(!arg || wcslen(arg)!=32)return 1;
    for(auto p=arg;*p;p++)if(!iswxdigit(*p))return 1;
    std::wstring name=std::wstring(L"KyriaTiming_")+arg;
    auto pipe=CreateFileW((std::wstring(L"\\\\.\\pipe\\")+name).c_str(),
        GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr);
    if(pipe==INVALID_HANDLE_VALUE)return 1;
    int code=run(pipe,name);
    CloseHandle(pipe);
    return code;
}
