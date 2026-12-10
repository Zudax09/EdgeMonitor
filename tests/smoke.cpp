// Run against a fresh instance on a desktop without the virtual driver.
// Exercises setup cancellation, the controls menu, and clean exit without elevation.
#include <windows.h>
#include <iostream>
static HWND waitFor(const wchar_t* cls,const wchar_t* title){
    for(int i=0;i<100;i++){if(auto w=FindWindowW(cls,title))return w; Sleep(50);}
    return nullptr;
}
static void key(WORD k){
    INPUT packet[2]{};for(auto& p:packet){p.type=INPUT_KEYBOARD;p.ki.wVk=k;}
    packet[1].ki.dwFlags=KEYEVENTF_KEYUP;SendInput(2,packet,sizeof(INPUT));Sleep(90);
}
int main(){
    HWND app=waitFor(L"EdgeMonitorController",L"EdgeMonitor");
    HWND prompt=waitFor(L"#32770",L"Set up EdgeMonitor");
    if(!app || !prompt){std::cerr<<"Missing setup window\n";return 1;}
    SendMessageW(prompt,WM_COMMAND,IDNO,0);
    PostMessageW(app,WM_HOTKEY,2,0);
    auto menu=waitFor(L"#32768",nullptr);
    if(!menu){std::cerr<<"Controls menu failed to open\n";return 2;}
    key(VK_END);key(VK_RETURN);
    for(int i=0;i<100 && IsWindow(app);i++) Sleep(30);
    if(IsWindow(app)){std::cerr<<"Exit did not close controller\n";return 3;}
    std::cout<<"Packaged Windows executable: setup cancellation, hotkey controls and exit passed.\n";
}
