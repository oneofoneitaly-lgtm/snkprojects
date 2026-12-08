/*
    SNK Tune - (c) SNK Projects
    Registro diagnostico: %APPDATA%\SNK Projects\SNKTune.log
    Ogni riga viene scritta subito su disco, cosi' dopo un crash l'ultima riga
    indica il punto esatto in cui il plugin si e' fermato.
*/
#pragma once
#include <juce_core/juce_core.h>

namespace snklog
{
    inline juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("SNK Projects").getChildFile ("SNKTune.log");
    }

    inline void write (const juce::String& msg)
    {
        static juce::CriticalSection lock;
        const juce::ScopedLock sl (lock);
        auto f = file();
        f.getParentDirectory().createDirectory();
        if (f.getSize() > 512 * 1024) f.deleteFile();
        f.appendText (juce::Time::getCurrentTime().toString (true, true, true, true) + "  " + msg + "\r\n",
                      false, false, "\r\n");
    }

    /** scrive solo le prime N volte (per le funzioni chiamate di continuo) */
    struct Once
    {
        std::atomic<int> left { 3 };
        void operator() (const juce::String& msg) { if (left.fetch_sub (1) > 0) write (msg); }
    };
}
