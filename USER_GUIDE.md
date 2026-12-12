# Local sample workflow

1. Open the standalone app or load the SampleSurf instrument in a compatible VST3 host.
2. Choose **Open audio** or drop a mono or stereo audio file onto the window. The waveform, sample rate and channel layout appear in the editor.
3. Drag across the waveform to select a range. Drag either end of the highlighted range to adjust it. Use **Select all** to include the full file.
4. Choose **Play** to audition the selection and **Stop** to end playback. Set **Loop** before playing to repeat the range.
5. Choose **Export WAV** to save the range as a 24-bit PCM WAV at the source sample rate. Your original file remains available for more edits.
6. Choose **Prepare drag** to render a persistent file, then drag **Drag WAV** into the DAW. If the destination rejects the drag, import the WAV shown in the status line through the DAW's file browser.

Drag exports go into `SampleSurf/Exports` in your Music directory. To use a different export directory, set `SAMPLESURF_EXPORT_DIR` to its absolute path before launching the standalone app or the DAW. Keep these files if you use them in a DAW project. The plugin restores the source file by path, so keep imported source files available.


## Record browser audio on Windows

1. Build the `browser-dev` preset and open SampleSurf. Choose **Browser** and navigate to audio you have permission to record.
2. Leave **Monitor** enabled to hear the browser through SampleSurf. In a DAW, listening requires the host to process the plugin's audio output. The recorder can still capture while the host's transport is stopped.
3. Choose **Record browser**, play the source, then choose **Stop recording**. SampleSurf saves the take in `SampleSurf/Recordings` under your Music directory and opens it in the waveform editor.
4. Select the part you want. Choose **Export WAV** to save a 24-bit PCM copy, or choose **Prepare drag** and drag **Drag WAV** into your host.

The take is saved as a 48 kHz stereo float WAV. Switching to **Waveform** keeps browsing and recording active. Closing the editor ends the take and saves it if capture completed without errors.
