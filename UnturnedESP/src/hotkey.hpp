#pragma once

class ToggleHotkey {
public:
    bool pressed(int virtualKey,bool down,bool allowed) {
        if(virtualKey!=key_) { key_=virtualKey; armed_=false; }
        if(!allowed || virtualKey<=0 || virtualKey>=256) { armed_=false; return false; }
        if(!down) { armed_=true; return false; }
        if(!armed_) return false;
        armed_=false;
        return true;
    }

private:
    int key_=0;
    bool armed_=false;
};
