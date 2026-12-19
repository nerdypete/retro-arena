# Diagrams {#diagrams}

Hand-drawn diagrams that complement the ones Doxygen generates automatically
(class, collaboration, include and call graphs on each class/file page).
Both are rendered by tools that ship with Doxygen + Graphviz.

## Components

@dot
digraph components {
    rankdir=TB;
    node [shape=box, style="rounded,filled", fillcolor="#eef3fb", fontname="Helvetica", fontsize=10];
    edge [fontname="Helvetica", fontsize=9];

    live    [label="nes_live\n(FLTK window)", URL="\ref nes_live.cpp"];
    agent   [label="your AI / training code", style="rounded,dashed"];
    canvas  [label="NesCanvas", URL="\ref NesCanvas"];
    window  [label="GameWindow", URL="\ref GameWindow"];
    zelda   [label="ZeldaGame\nwhat the game means", URL="\ref ZeldaGame"];
    core    [label="NesCore\nrunning an emulator", URL="\ref NesCore"];
    sink    [label="<<interface>>\nIFrameSink", URL="\ref IFrameSink"];
    stream  [label="GameStreamer", URL="\ref GameStreamer"];
    so      [label="fceumm_libretro.so", shape=component, fillcolor="#f5f5f5"];

    live   -> window [label="creates"];
    window -> canvas [label="forwards keys"];
    live   -> canvas [label="consume_buttons()"];
    live   -> zelda  [label="step(), hud_state(), frame()"];
    agent  -> zelda  [label="reset(), step()"];
    zelda  -> core   [label="owns (composition)", arrowtail=diamond, dir=both];
    core   -> sink   [label="onFrame()", style=dashed];
    stream -> sink   [arrowhead=empty, label="implements"];
    core   -> so     [label="dlopen() + C callbacks"];
}
@enddot

## One frame: `ZeldaGame::step()`

@msc
hscale="1.4";
Agent, ZeldaGame, NesCore, Core [label="libretro core"];

Agent     => ZeldaGame [label="step(buttons, frames)"];
ZeldaGame => NesCore   [label="set_buttons(mask)"];
--- [label="repeat for each frame"];
ZeldaGame => NesCore   [label="run()"];
NesCore   => Core      [label="retro_run()"];
Core      => NesCore   [label="input_state_cb()"];
NesCore   >> Core      [label="button mask"];
Core      => NesCore   [label="video_cb(XRGB8888)"];
NesCore   box NesCore  [label="convert to RGB24\nif render_"];
ZeldaGame box ZeldaGame [label="compute_reward(), is_done()"];
---;
ZeldaGame >> Agent     [label="StepResult{reward, done}"];
@endmsc
