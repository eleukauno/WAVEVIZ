#include "Recorder.h"

namespace
{
    juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "WaveViz";
        o.filenameSuffix = ".settings";
        o.folderName = "WaveViz";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }

    int even (int v) { return v & ~1; }

    class FrameWriterJob : public juce::ThreadPoolJob
    {
    public:
        FrameWriterJob (juce::Image img, juce::File f)
            : ThreadPoolJob ("frame"), image (std::move (img)), file (std::move (f)) {}

        JobStatus runJob() override
        {
            file.deleteFile();
            if (auto out = file.createOutputStream())
            {
                juce::JPEGImageFormat jpg;
                jpg.setQuality (0.92f);
                jpg.writeImageToStream (image, *out);
            }
            return jobHasFinished;
        }

    private:
        juce::Image image;
        juce::File file;
    };

    juce::String quote (const juce::String& s) { return "\"" + s + "\""; }
}

VideoRecorder::VideoRecorder (WaveVizProcessor& p)
    : proc (p), settings (settingsOptions())
{
}

VideoRecorder::~VideoRecorder()
{
    if (state == State::recording)
        proc.stopAudioRecording();
    pool.removeAllJobs (false, 10000);
}

juce::Rectangle<int> VideoRecorder::canvasFor (Format f)
{
    switch (f)
    {
        case Format::horizontal: return { 0, 0, 1920, 1080 };
        case Format::square:     return { 0, 0, 1080, 1080 };
        default:                 return { 0, 0, 1080, 1920 };
    }
}

juce::String VideoRecorder::start (Format f, RenderFn fn, VideoOverlay ov)
{
    if (isBusy())
        return "Ya hay una grabación en curso.";

    format = f;
    render = std::move (fn);
    overlay = std::move (ov);
    overlay.innerRect = { even (overlay.innerRect.getX()), even (overlay.innerRect.getY()),
                          even (overlay.innerRect.getWidth()), even (overlay.innerRect.getHeight()) };

    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S");
    const auto root = juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("WaveViz Recordings");
    sessionDir = root.getChildFile ("WaveViz_" + stamp);
    framesDir  = sessionDir.getChildFile ("frames");
    wavFile    = sessionDir.getChildFile ("audio.wav");
    borderFile = sessionDir.getChildFile ("border.png");
    outputFile = root.getChildFile ("WaveViz_" + stamp + ".mp4");

    if (! framesDir.createDirectory())
        return "No pude crear la carpeta en el Escritorio: " + sessionDir.getFullPathName();

    // Capa del marco (va encima del video en ffmpeg)
    if (overlay.file.existsAsFile())
    {
        const auto canvas = canvasFor (format);
        juce::Image border (juce::Image::ARGB, canvas.getWidth(), canvas.getHeight(), true);
        {
            juce::Graphics g (border);
            render (g, canvas, 1);
        }
        if (auto out = borderFile.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (border, *out);
    }

    if (! proc.startAudioRecording (wavFile))
        return "No pude empezar a grabar el audio.";

    framesSubmitted = 0;
    droppedWarnings = 0;
    message.clear();
    state = State::recording;
    return {};
}

void VideoRecorder::stop()
{
    if (state != State::recording)
        return;

    proc.stopAudioRecording();
    state = State::finishing;
}

void VideoRecorder::tick()
{
    if (state == State::recording)
    {
        const double sr = juce::jmax (1.0, proc.getCurrentSampleRate());
        const auto due = (juce::int64) ((double) proc.getRecordedSamples() * fps / sr);
        if (due <= framesSubmitted)
            return;

        if (pool.getNumJobs() > 90)
        {
            // La compu no da abasto: repetimos cuadros para no perder la sincronía
            ++droppedWarnings;
        }

        const auto canvas = canvasFor (format);
        juce::Image frame (juce::Image::RGB, canvas.getWidth(), canvas.getHeight(), false);
        {
            juce::Graphics g (frame);
            render (g, canvas, 0);
        }

        // Si el timer se atrasó, el mismo cuadro cubre los que faltan
        for (; framesSubmitted < due; ++framesSubmitted)
            pool.addJob (new FrameWriterJob (frame, framesDir.getChildFile (juce::String (framesSubmitted).paddedLeft ('0', 6) + ".jpg")), true);
        return;
    }

    if (state == State::finishing)
    {
        if (pool.getNumJobs() > 0)
            return;

        if (framesSubmitted == 0)
        {
            fail ("La grabación fue demasiado corta.");
            return;
        }

        writeScripts();

        const auto ffmpeg = findFfmpeg();
        if (ffmpeg == juce::File() && ! settings.containsKey ("ffmpegCommand"))
        {
            state = State::failed;
            message = "Falta ffmpeg";
            askForFfmpegAndEncode();
            return;
        }
        launchEncode (ffmpeg);
        return;
    }

    if (state == State::encoding && ffmpegProcess != nullptr && ! ffmpegProcess->isRunning())
    {
        const auto code = ffmpegProcess->getExitCode();
        ffmpegProcess.reset();

        if (code == 0 && outputFile.existsAsFile())
        {
            framesDir.deleteRecursively();
            state = State::done;
            message = "Listo: " + outputFile.getFileName();
            outputFile.revealToUser();
        }
        else
        {
            fail ("ffmpeg falló (código " + juce::String (code) + "). Probá con render en la carpeta de la grabación.");
            sessionDir.revealToUser();
        }
    }
}

juce::File VideoRecorder::findFfmpeg()
{
    juce::StringArray candidates;
    const auto saved = settings.getValue ("ffmpegPath");
    if (saved.isNotEmpty())
        candidates.add (saved);

   #if JUCE_WINDOWS
    candidates.add ("C:\\ffmpeg\\bin\\ffmpeg.exe");
    candidates.add (juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("ffmpeg\\bin\\ffmpeg.exe").getFullPathName());
    candidates.add (juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                        .getChildFile ("AppData\\Local\\Microsoft\\WinGet\\Links\\ffmpeg.exe").getFullPathName());
   #else
    candidates.add ("/opt/homebrew/bin/ffmpeg");
    candidates.add ("/usr/local/bin/ffmpeg");
    candidates.add ("/usr/bin/ffmpeg");
   #endif

    for (auto& c : candidates)
        if (juce::File::isAbsolutePath (c) && juce::File (c).existsAsFile())
            return juce::File (c);

    // ¿Está en el PATH?
    juce::ChildProcess test;
    if (test.start (juce::StringArray { "ffmpeg", "-version" }, 0)
        && test.waitForProcessToFinish (5000) && test.getExitCode() == 0)
    {
        settings.setValue ("ffmpegCommand", "ffmpeg");
        return {};
    }
    settings.removeValue ("ffmpegCommand");
    return {};
}

juce::StringArray VideoRecorder::buildArgs (const juce::String& ffmpeg, bool forScript) const
{
    auto path = [&] (const juce::File& f, const juce::String& relative)
    {
        return forScript ? relative : f.getFullPathName();
    };

    juce::StringArray a { ffmpeg, "-y", "-loglevel", "error",
                          "-framerate", juce::String (fps), "-start_number", "0",
                          "-i", path (framesDir, "frames") + (forScript ? "/" : juce::File::getSeparatorString()) + "%06d.jpg" };

    const bool withVideo = overlay.file.existsAsFile();
    if (withVideo)
    {
        a.addArray ({ "-stream_loop", "-1", "-ss", juce::String (overlay.startOffsetSeconds, 3),
                      "-i", overlay.file.getFullPathName(),
                      "-i", path (borderFile, "border.png") });
    }
    a.addArray ({ "-i", path (wavFile, "audio.wav") });

    if (withVideo)
    {
        const auto& r = overlay.innerRect;
        const auto filter = "[1:v]scale=" + juce::String (r.getWidth()) + ":" + juce::String (r.getHeight())
                          + ":force_original_aspect_ratio=increase,crop=" + juce::String (r.getWidth()) + ":" + juce::String (r.getHeight())
                          + ",setsar=1[v];[0:v][v]overlay=" + juce::String (r.getX()) + ":" + juce::String (r.getY())
                          + "[b];[b][2:v]overlay=0:0,format=yuv420p[out]";
        a.addArray ({ "-filter_complex", filter, "-map", "[out]", "-map", "3:a" });
    }
    else
    {
        a.addArray ({ "-map", "0:v", "-map", "1:a", "-pix_fmt", "yuv420p" });
    }

    a.addArray ({ "-c:v", "libx264", "-preset", "veryfast", "-crf", "18", "-r", juce::String (fps),
                  "-c:a", "aac", "-b:a", "320k", "-shortest", "-movflags", "+faststart",
                  path (outputFile, "../" + outputFile.getFileName()) });
    return a;
}

void VideoRecorder::writeScripts() const
{
    auto joinQuoted = [] (const juce::StringArray& args, bool batch)
    {
        juce::StringArray out;
        for (auto s : args)
        {
            if (batch)
                s = s.replace ("%", "%%");
            out.add (s.containsAnyOf (" []:;=,/\\%") || s.isEmpty() ? quote (s) : s);
        }
        return out.joinIntoString (" ");
    };

    sessionDir.getChildFile ("render.bat").replaceWithText (
        "@echo off\r\ncd /d \"%~dp0\"\r\n" + joinQuoted (buildArgs ("ffmpeg", true), true) + "\r\npause\r\n");

    auto mac = sessionDir.getChildFile ("render.command");
    mac.replaceWithText ("#!/bin/bash\ncd \"$(dirname \"$0\")\"\n"
                         "export PATH=\"/opt/homebrew/bin:/usr/local/bin:$PATH\"\n"
                         + joinQuoted (buildArgs ("ffmpeg", true), false) + "\n");
    mac.setExecutePermission (true);

    sessionDir.getChildFile ("LEEME.txt").replaceWithText (
        "Si el mp4 no se generó solo, instalá ffmpeg (ffmpeg.org) y abrí:\n"
        "  Windows: render.bat\n  Mac: render.command\n"
        "El video queda en la carpeta 'WaveViz Recordings' del Escritorio.\n");
}

void VideoRecorder::launchEncode (const juce::File& ffmpeg)
{
    const auto exe = ffmpeg.existsAsFile() ? ffmpeg.getFullPathName()
                                           : settings.getValue ("ffmpegCommand", "ffmpeg");
    ffmpegProcess = std::make_unique<juce::ChildProcess>();

    // Sin capturar la salida: así ffmpeg nunca se traba esperando que la leamos
    if (! ffmpegProcess->start (buildArgs (exe, false), 0))
    {
        ffmpegProcess.reset();
        fail ("No pude ejecutar ffmpeg.");
        sessionDir.revealToUser();
        return;
    }

    state = State::encoding;
    message = "Exportando mp4...";
}

void VideoRecorder::askForFfmpegAndEncode()
{
    juce::AlertWindow::showOkCancelBox (
        juce::MessageBoxIconType::QuestionIcon, "WaveViz",
        "Para crear el mp4 hace falta ffmpeg (gratis, ffmpeg.org).\n\n"
        "Si ya lo tenés, elegí el archivo ffmpeg" +
       #if JUCE_WINDOWS
        juce::String (".exe") +
       #else
        juce::String() +
       #endif
        ". Si no, la grabación quedó guardada y podés convertirla después con render en su carpeta.",
        "Elegir ffmpeg", "Abrir carpeta", nullptr,
        juce::ModalCallbackFunction::create ([this] (int result)
        {
            if (result == 0)
            {
                sessionDir.revealToUser();
                message = "Guardado sin convertir (falta ffmpeg)";
                return;
            }

            chooser = std::make_unique<juce::FileChooser> ("Elegí ffmpeg", juce::File(),
                                                          #if JUCE_WINDOWS
                                                           "ffmpeg.exe"
                                                          #else
                                                           "*"
                                                          #endif
                                                           );
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      const auto f = fc.getResult();
                                      if (! f.existsAsFile())
                                      {
                                          message = "Guardado sin convertir (falta ffmpeg)";
                                          sessionDir.revealToUser();
                                          return;
                                      }
                                      settings.setValue ("ffmpegPath", f.getFullPathName());
                                      settings.saveIfNeeded();
                                      launchEncode (f);
                                  });
        }));
}

void VideoRecorder::fail (const juce::String& why)
{
    state = State::failed;
    message = why;
}

juce::String VideoRecorder::getStatusText() const
{
    switch (state)
    {
        case State::recording:
        {
            const auto secs = (int) (framesSubmitted / fps);
            auto t = juce::String::formatted ("REC %02d:%02d", secs / 60, secs % 60);
            if (droppedWarnings > 0)
                t << "  (lento)";
            return t;
        }
        case State::finishing: return "Guardando cuadros...";
        default:               return message;
    }
}
