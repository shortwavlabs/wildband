// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
//
// LE-07 (docs/p1/LOOP-EDITOR.md) in the real window, shared by the standalone's check (DepthCheck.cpp) and the plug-ins'
// (EditorCheck.cpp): a loop captured through the instrument's own callbacks, then each gesture by mouse on LOOP's
// waveform (double-click adds, click selects, drag moves, alt-click removes), each read back from the engine.
#pragma once

#include <cmath>
#include <functional>

/** mouse: the check's own (down, up, drag, send, stroke, pump-free). main: the component the mouse's points are in.
    callbacks (seconds): runs the instrument's audio for that long. Returns what failed, empty if nothing did. */
template <class Mouse>
juce::String loopEditorByMouse (Mouse& mouse, juce::Component& main, wildband::ui::LoopPanel& panel, wildband::Instrument& in,
                                const std::function<void (double)>& callbacks, const std::function<void (const char*)>& snap)
{
    using namespace wildband;
    auto& wave = panel.waveform;
    const auto plot = wave.getLocalBounds().toFloat().reduced (4.0f, 3.0f);
    auto at = [&] (float u) { return main.getLocalPoint (&wave, juce::Point<float> (plot.getX() + u * plot.getWidth(), plot.getCentreY())); };
    auto settle = [&] { callbacks (0.05); panel.show (in); juce::MessageManager::getInstance()->runDispatchLoopUntil (60); };
    const auto& loop = in.engine.looper();
    juce::String failed;

    callbacks (0.05);           // the first callback after a prepare: a press counted before it is not a press (LP-04)
    in.loopActions[kLoopCapture].fetch_add (1);
    callbacks (0.6);
    in.loopActions[kLoopCapture].fetch_add (1);
    settle();
    const double used = (double) loop.capturedFrames(), pixel = used / plot.getWidth();
    if (loop.state() != loop::State::playing || used <= 0.0) return "no loop to edit (state " + juce::String ((int) loop.state()) + ")";
    auto near = [&] (size_t frame, float u) { return std::abs ((double) frame - u * used) <= 2.0 * pixel; };

    mouse.down (at (0.5f)); mouse.up (at (0.5f)); mouse.down (at (0.5f)); mouse.up (at (0.5f));
    settle();
    if (loop.splices().count() != 2 || ! near (loop.splices().at (1)->start, 0.5f)) failed << "double-click did not add a marker at the middle; ";
    juce::MessageManager::getInstance()->runDispatchLoopUntil (520);      // beyond the double-click time
    mouse.down (at (0.75f)); mouse.up (at (0.75f));
    settle();
    if (loop.splices().current() != 1) failed << "a click did not select the second splice; ";
    snap ("1e-loop-editor.png");
    juce::MessageManager::getInstance()->runDispatchLoopUntil (520);
    mouse.down (at (0.5f));
    for (int i = 1; i <= 12; ++i) mouse.drag (at (0.5f - 0.2f * (float) i / 12.0f));
    mouse.up (at (0.3f));
    settle();
    if (loop.splices().count() != 2 || ! near (loop.splices().at (1)->start, 0.3f)) failed << "a drag did not move the marker to 30 %; ";
    juce::MessageManager::getInstance()->runDispatchLoopUntil (520);
    const int alt = juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier;
    mouse.move (at (0.3f)); mouse.send (at (0.3f), alt); mouse.send (at (0.3f), juce::ModifierKeys::altModifier);
    settle();
    if (loop.splices().count() != 1) failed << "alt-click did not remove the marker; ";
    in.loopActions[kLoopClear].fetch_add (1);
    settle();
    return failed;
}
