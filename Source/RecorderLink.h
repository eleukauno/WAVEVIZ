#pragma once

#include <juce_core/juce_core.h>

// Comunicación entre WaveViz (plugin) y WaveViz Recorder (app) con archivos chicos:
//   control.txt  (lo escribe el Recorder)  "start\n<id>\n<ruta.wav>"  o  "stop\n<id>"
//   ack.txt      (lo escribe el plugin)    "started\n<id>\n<ms epoch>"  o  "stopped\n<id>"
namespace RecorderLink
{
    inline juce::File folder()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("WaveViz Recorder");
    }

    inline juce::File controlFile() { return folder().getChildFile ("control.txt"); }
    inline juce::File ackFile()     { return folder().getChildFile ("ack.txt"); }

    inline juce::StringArray readLines (const juce::File& f)
    {
        juce::StringArray lines;
        if (f.existsAsFile())
            lines.addLines (f.loadFileAsString());
        lines.trim();
        lines.removeEmptyStrings();
        return lines;
    }

    inline void write (const juce::File& f, const juce::String& text)
    {
        folder().createDirectory();
        // Escribimos en un temporal y renombramos: el otro proceso nunca lee un archivo a medias
        auto tmp = f.getSiblingFile (f.getFileName() + ".tmp");
        if (tmp.replaceWithText (text))
            tmp.moveFileTo (f);
    }
}
