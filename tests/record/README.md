# Recording an emulator demo

This optional helper records only the SovaCut window. It does not record audio, the system panel or the file picker in another application. Use a neutral test clip. Recording affects timing. Use the regular build for performance checks.

In a temporary QA checkout, include `../tests/record/record.h` from `src/main.cpp`. After the root object check and before `app.exec()`, add the following.

```cpp
auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
QObject::connect(&controller, &Controller::stateChanged, &app,
                 [window, &controller, armed = false]() mutable {
    if (!armed && controller.state() == QStringLiteral("editor")) {
        armed = true;
        armRecording(window);
    }
});
```

Build and launch this test copy. Open the sample, wait for the preview and start the first gesture. The helper samples the window for 20 seconds, starting at that gesture. Keep the application visible throughout the take. Call `startRecording(window)` instead of `armRecording(window)` to start immediately when entering the editor.

Once a `done` marker appears, copy the complete timestamped directory under `~/.cache/sovacut.sovadev/demo/` from the emulator to the host. Pass its local path and an unused output path to the host script. It needs Python 3 and FFmpeg with libx264.

```sh
python3 tests/record/assemble.py /path/to/recording-directory outputs/demo.mp4
```

The recorder targets ten captures per second and skips samples while writing the preceding image. The script uses actual capture timestamps for a 30 fps MP4 and preserves the window aspect ratio. Discard the temporary checkout and captured frames after checking the video. Keep the recording hook out of distributed packages.
