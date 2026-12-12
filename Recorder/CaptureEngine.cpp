#include "CaptureEngine.h"
#include "../Source/RecorderLink.h"

using namespace juce;

namespace
{
    PropertiesFile::Options propsOptions()
    {
        PropertiesFile::Options o;
        o.applicationName = "WaveViz Recorder";
        o.filenameSuffix = ".settings";
        o.folderName = "WaveViz Recorder";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }

    bool runsOk (const StringArray& args, int timeoutMs = 15000)
    {
        ChildProcess p;
        if (! p.start (args, 0))
            return false;
        if (! p.waitForProcessToFinish (timeoutMs))
        {
            p.kill();
            return false;
        }
        return p.getExitCode() == 0;
    }

    String ffmpegExeName()
    {
       #if JUCE_WINDOWS
        return "ffmpeg.exe";
       #else
        return "ffmpeg";
       #endif
    }
}

CaptureEngine::CaptureEngine() : Thread ("WaveViz encoder detection"), props (propsOptions())
{
    ffmpeg = locateFfmpeg();
    if (hasFfmpeg())
        startThread();
}

CaptureEngine::~CaptureEngine()
{
    stopThread (20000);
    if (capture != nullptr)
        capture->kill();
    if (linkId.isNotEmpty() && state == State::recording)
        RecorderLink::write (RecorderLink::controlFile(), "stop\n" + linkId);
}

//==============================================================================
String CaptureEngine::locateFfmpeg()
{
    StringArray candidates;
    candidates.add (File::getSpecialLocation (File::currentExecutableFile).getParentDirectory().getChildFile (ffmpegExeName()).getFullPathName());
    candidates.add (props.getValue ("ffmpegPath"));
   #if JUCE_WINDOWS
    candidates.add ("C:\\ffmpeg\\bin\\ffmpeg.exe");
    candidates.add (File::getSpecialLocation (File::userHomeDirectory).getChildFile ("AppData\\Local\\Microsoft\\WinGet\\Links\\ffmpeg.exe").getFullPathName());
   #else
    candidates.add ("/opt/homebrew/bin/ffmpeg");
    candidates.add ("/usr/local/bin/ffmpeg");
    candidates.add ("/usr/bin/ffmpeg");
   #endif

    for (auto& c : candidates)
        if (c.isNotEmpty() && File::isAbsolutePath (c) && File (c).existsAsFile())
            return c;

    if (runsOk ({ "ffmpeg", "-version" }, 5000))
        return "ffmpeg";

    return {};
}

void CaptureEngine::setFfmpegPath (const File& f)
{
    if (! f.existsAsFile())
        return;
    props.setValue ("ffmpegPath", f.getFullPathName());
    props.saveIfNeeded();
    ffmpeg = f.getFullPathName();
    stopThread (2000);
    startThread();
}

void CaptureEngine::run()
{
    // Probamos los codificadores por placa de video: usan casi nada de procesador
   #if JUCE_WINDOWS
    const StringArray candidates { "h264_nvenc", "h264_amf", "h264_qsv" };
   #elif JUCE_MAC
    const StringArray candidates { "h264_videotoolbox" };
   #else
    const StringArray candidates;
   #endif

    for (auto& enc : candidates)
    {
        if (threadShouldExit())
            return;

        const auto pixFmt = enc == "h264_qsv" ? "nv12" : "yuv420p";
        if (runsOk ({ ffmpeg, "-hide_banner", "-loglevel", "error", "-f", "lavfi", "-i", "color=c=black:s=1280x720:r=30",
                      "-frames:v", "10", "-pix_fmt", pixFmt, "-c:v", enc, "-f", "null", "-" }))
        {
            encoder = enc;
            return;
        }
    }
    encoder = "libx264";
}

String CaptureEngine::getEncoderDescription() const
{
    if (isThreadRunning())          return "Buscando placa de video...";
    if (encoder == "h264_nvenc")    return "Placa de video NVIDIA (liviano)";
    if (encoder == "h264_amf")      return "Placa de video AMD (liviano)";
    if (encoder == "h264_qsv")      return "Gráficos Intel (liviano)";
    if (encoder == "h264_videotoolbox") return "Codificador de Mac (liviano)";
    return "Procesador (x264)";
}

StringArray CaptureEngine::encoderArgs (bool high) const
{
    if (encoder == "h264_nvenc")
        return { "-c:v", "h264_nvenc", "-preset", high ? "p5" : "p2", "-rc", "vbr", "-cq", high ? "18" : "24", "-b:v", "0" };
    if (encoder == "h264_amf")
        return { "-c:v", "h264_amf", "-quality", high ? "quality" : "speed", "-rc", "cqp",
                 "-qp_i", high ? "18" : "24", "-qp_p", high ? "20" : "26" };
    if (encoder == "h264_qsv")
        return { "-c:v", "h264_qsv", "-preset", high ? "medium" : "veryfast", "-global_quality", high ? "20" : "26" };
    if (encoder == "h264_videotoolbox")
        return { "-c:v", "h264_videotoolbox", "-b:v", high ? "20M" : "10M" };
    return { "-c:v", "libx264", "-preset", high ? "veryfast" : "ultrafast", "-tune", "zerolatency", "-crf", high ? "18" : "23" };
}

//==============================================================================
String CaptureEngine::start (const Settings& s)
{
    if (isBusy())
        return "Ya está grabando.";
    if (! hasFfmpeg())
        return "Falta ffmpeg.";
    if (s.physicalArea.getWidth() < 64 || s.physicalArea.getHeight() < 64)
        return "El recuadro es demasiado chico.";

    settings = s;
    const auto stamp = Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S");
    settings.outputFolder.createDirectory();
    partsDir   = settings.outputFolder.getChildFile ("WaveViz_" + stamp + "_partes");
    videoFile  = partsDir.getChildFile ("video.mkv");
    wavFile    = partsDir.getChildFile ("audio.wav");
    outputFile = settings.outputFolder.getChildFile ("WaveViz_" + stamp + ".mp4");
    if (! partsDir.createDirectory())
        return "No pude crear la carpeta: " + partsDir.getFullPathName();

    audioStartMs = videoStartMs = stopMs = 0;
    audioStopped = false;
    linkId = String (Time::currentTimeMillis()) + "-" + String (Random::getSystemRandom().nextInt (100000));

    // 1) Pedimos el audio a WaveViz (tarda ~0,1 s en arrancar)
    if (settings.withAudio)
        RecorderLink::write (RecorderLink::controlFile(),
                             "start\n" + linkId + "\n" + wavFile.getFullPathName() + "\n" + String (Time::currentTimeMillis()));

    // 2) Captura de video
    const auto& a = settings.physicalArea;
    const int tw = settings.targetW, th = settings.targetH;
    const bool hw = encoder != "libx264";

    StringArray args { ffmpeg, "-hide_banner", "-loglevel", "error", "-nostats", "-y" };
    String filter;

   #if JUCE_WINDOWS
    args.addArray ({ "-f", "gdigrab", "-framerate", String (settings.fps),
                     "-offset_x", String (a.getX()), "-offset_y", String (a.getY()),
                     "-video_size", String (a.getWidth()) + "x" + String (a.getHeight()),
                     "-draw_mouse", "0", "-i", "desktop" });
   #elif JUCE_MAC
    args.addArray ({ "-f", "avfoundation", "-framerate", String (settings.fps), "-capture_cursor", "0",
                     "-i", "Capture screen 0:none" });
    filter << "crop=" << a.getWidth() << ":" << a.getHeight() << ":" << a.getX() << ":" << a.getY() << ",";
   #else
    args.addArray ({ "-f", "x11grab", "-framerate", String (settings.fps),
                     "-video_size", String (a.getWidth()) + "x" + String (a.getHeight()),
                     "-i", ":0.0+" + String (a.getX()) + "," + String (a.getY()) });
   #endif

    filter << "scale=" << tw << ":" << th << ":force_original_aspect_ratio=decrease:flags=lanczos,"
           << "pad=" << tw << ":" << th << ":(ow-iw)/2:(oh-ih)/2:color=black,"
           << "format=" << (hw ? (encoder == "h264_qsv" ? "nv12" : "yuv420p") : "yuv420p");

    args.addArray ({ "-vf", filter, "-r", String (settings.fps), "-g", String (settings.fps * 2) });
    args.addArray (encoderArgs (settings.highQuality));
    // Matroska resiste que cortemos el proceso; clusters cortos = se pierde casi nada al final
    args.addArray ({ "-f", "matroska", "-cluster_time_limit", "500", "-flush_packets", "1", videoFile.getFullPathName() });

    capture = std::make_unique<ChildProcess>();
    if (! capture->start (args, 0))
    {
        capture.reset();
        fail ("No pude ejecutar ffmpeg.");
        return message;
    }

    launchMs = Time::currentTimeMillis();
    state = State::recording;
    message = "Grabando...";
    return {};
}

void CaptureEngine::stop()
{
    if (state != State::recording)
        return;

    stopMs = Time::currentTimeMillis();
    if (capture != nullptr)
    {
        capture->kill();
        capture->waitForProcessToFinish (3000);
        capture.reset();
    }

    if (settings.withAudio && audioStartMs > 0)
        RecorderLink::write (RecorderLink::controlFile(), "stop\n" + linkId);
    else
        audioStopped = true;

    state = State::stopping;
    message = "Guardando...";
}

double CaptureEngine::getElapsedSeconds() const
{
    if (state != State::recording)
        return 0.0;
    const auto from = videoStartMs > 0 ? videoStartMs : launchMs;
    return (double) (Time::currentTimeMillis() - from) / 1000.0;
}

void CaptureEngine::tick()
{
    const auto now = Time::currentTimeMillis();

    if (state == State::recording)
    {
        // ffmpeg se cerró solo: algo falló (zona fuera de pantalla, permisos...)
        if (capture != nullptr && ! capture->isRunning())
        {
            const auto code = capture->getExitCode();
            capture.reset();
            if (settings.withAudio)
                RecorderLink::write (RecorderLink::controlFile(), "stop\n" + linkId);
           #if JUCE_MAC
            fail ("ffmpeg se detuvo (código " + String (code) + "). En Mac, dale permiso de 'Grabación de pantalla' a WaveViz Recorder en Ajustes del Sistema → Privacidad.");
           #else
            fail ("ffmpeg se detuvo (código " + String (code) + "). Revisá que el recuadro esté completo dentro de la pantalla.");
           #endif
            return;
        }

        // Momento aproximado del primer cuadro (para sincronizar el audio)
        if (videoStartMs == 0 && videoFile.getSize() > 0)
            videoStartMs = now;

        if (settings.withAudio && audioStartMs == 0)
        {
            const auto ack = RecorderLink::readLines (RecorderLink::ackFile());
            if (ack.size() >= 3 && ack[0] == "started" && ack[1] == linkId)
                audioStartMs = ack[2].getLargeIntValue();
            else if (now - launchMs > 2000)
                message = "Grabando SIN audio: activá 'Audio → Recorder' en el WaveViz del master";
        }
        return;
    }

    if (state == State::stopping)
    {
        if (! audioStopped)
        {
            const auto ack = RecorderLink::readLines (RecorderLink::ackFile());
            audioStopped = (ack.size() >= 2 && ack[0] == "stopped" && ack[1] == linkId) || now - stopMs > 4000;
            if (! audioStopped)
                return;
        }
        launchMux();
        return;
    }

    if (state == State::muxing && mux != nullptr && ! mux->isRunning())
    {
        const auto code = mux->getExitCode();
        mux.reset();
        if (code == 0 && outputFile.getSize() > 0)
        {
            partsDir.deleteRecursively();
            state = State::done;
            message = "Listo: " + outputFile.getFileName();
        }
        else
        {
            fail ("No pude armar el mp4 (código " + String (code) + "). Las partes quedaron en " + partsDir.getFileName());
        }
    }
}

void CaptureEngine::launchMux()
{
    if (! videoFile.existsAsFile() || videoFile.getSize() == 0)
    {
        fail ("No se grabó video. Probá de nuevo con el recuadro dentro de la pantalla.");
        return;
    }

    StringArray args { ffmpeg, "-hide_banner", "-loglevel", "error", "-y", "-i", videoFile.getFullPathName() };
    const bool audio = settings.withAudio && audioStartMs > 0 && wavFile.getSize() > 44;

    if (audio)
    {
        const auto videoT0 = videoStartMs > 0 ? videoStartMs : launchMs;
        const double offset = (double) (audioStartMs - videoT0) / 1000.0 + settings.syncMs / 1000.0;
        if (offset >= 0.0)
            args.addArray ({ "-itsoffset", String (offset, 3) });
        else
            args.addArray ({ "-ss", String (-offset, 3) });
        args.addArray ({ "-i", wavFile.getFullPathName(),
                         "-map", "0:v:0", "-map", "1:a:0", "-c:v", "copy", "-c:a", "aac", "-b:a", "320k", "-shortest" });
    }
    else
    {
        args.addArray ({ "-map", "0:v:0", "-c:v", "copy" });
    }
    args.addArray ({ "-movflags", "+faststart", outputFile.getFullPathName() });

    mux = std::make_unique<ChildProcess>();
    if (! mux->start (args, 0))
    {
        mux.reset();
        fail ("No pude ejecutar ffmpeg para armar el mp4.");
        return;
    }
    state = State::muxing;
    message = "Armando el mp4...";
}

void CaptureEngine::fail (const String& why)
{
    state = State::failed;
    message = why;
}
