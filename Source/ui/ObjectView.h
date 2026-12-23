#pragma once
#include "PluginProcessor.h"
#include "AtmosLookAndFeel.h"
#include <juce_audio_devices/juce_audio_devices.h>

namespace atmos::ui
{
// Runs on the editor thread only. A MIDI port is acquired explicitly and
// never restored from project state. Logic owns the assignment and recording.
class ObjectView final : public juce::Component
{
public:
    explicit ObjectView (AtmosPannerAudioProcessor& p) : proc (p)
    {
        for (int i = 0; i < 4; ++i)
        {
            auto& s = sliders[i];
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 84, 32);
            s.setColour (juce::Slider::textBoxTextColourId, colours::text);
            s.setColour (juce::Slider::textBoxOutlineColourId, colours::border);
            s.setColour (juce::Slider::textBoxBackgroundColourId, colours::fieldDeep);
            addAndMakeVisible (s);
            attachments[i] = std::make_unique<Attachment> (proc.apvts, objectAxes[i], s);
            s.setNumDecimalPlacesToDisplay (i == 3 ? 1 : 3);
            s.setDoubleClickReturnValue (true, i == 1 ? 1.0 : 0.0);
            auto& b = learn[i];
            b.setButtonText ("CC " + juce::String (20 + i));
            b.setTooltip ("Logic Learn: send this axis alone on channel 1. Use Read while mapping.");
            b.onClick = [this, i]
            {
                if (! armed && connect())
                {
                    send (i, objectCC (i, raw (objectAxes[i])));
                    status = "Sent CC " + juce::String (20+i) + "   /   Check Logic Learn";
                }
            };
            addAndMakeVisible (b);
        }
        view.setButtonText ("TOP VIEW");
        view.setTooltip ("Switch between plan and 3D projection. Drag to edit XY at the anchor height.");
        view.onClick = [this] { spatial = !spatial; view.setButtonText (spatial ? "TOP VIEW" : "3D ROOM"); repaint(); };
        addAndMakeVisible (view);
        arm.setTooltip ("Requires Logic Controller Assignments and Touch. Sends CC only during playback. Keep this window open.");
        arm.onClick = [this]
        {
            if (armed) stop();
            else if (connect())
            {
                tick = proc.audioTick.load();
                armed = true;
                running = false;
                status = "Armed   /   Waiting for Logic playback";
                arm.setButtonText ("CANCEL");
                arm.setColour (juce::TextButton::buttonColourId, colours::danger);
                for (auto& b : learn) b.setEnabled (false);
            }
        };
        addAndMakeVisible (arm);
        link.setButtonText ("MIDI PORT");
        link.setTooltip ("Create the ORBITRA Object virtual source before opening Logic Controller Assignments.");
        link.onClick = [this] { if (connect()) status = "ORBITRA Object   /   MIDI channel 1"; };
        addAndMakeVisible (link);
        stop();
        const char* labels[] { "FRONT", "CENTRE", "REAR", "TOP" };
        for (int i = 0; i < 4; ++i)
        {
            snaps[i].setButtonText (labels[i]);
            snaps[i].onClick = [this, i]
            {
                proc.applyPresetValues ({{ "objectX", 0 }, { "objectY", i == 0 ? 1.f : i == 2 ? -1.f : 0.f },
                                         { "objectZ", i == 3 ? 1.f : 0.f }});
            };
            addAndMakeVisible (snaps[i]);
        }
    }

    ~ObjectView() override { finishDrag(); }

    void refresh()
    {
        if (armed && ! isShowing()) stop();
        if (armed)
        {
            const auto t = proc.audioTick.load();
            const auto now = juce::Time::getMillisecondCounterHiRes();
            if (t != tick)
            {
                tick = t;
                if (proc.live.transportPlaying.load() && proc.live.clockFromHost.load())
                {
                    const auto v = position (proc.live.phase.load());
                    const float values[] { v.x, v.y, v.z, raw ("size") };
                    for (int i = 0; i < 4; ++i)
                        send (i, objectCC (i, values[i]));
                    running = true;
                    lastTime = now;
                    status = "Sending CC 20-23   /   Check Logic automation";
                    arm.setButtonText ("STOP CC");
                }
                else if (running) stop();
            }
            if (running && now - lastTime > 400.) stop();
        }
        repaint();
    }

    void visibilityChanged() override
    {
        if (! isVisible()) { finishDrag(); stop(); port.reset(); link.setEnabled (true); link.setButtonText ("MIDI PORT"); }
    }

    void layout (int rightWidth)
    {
        bottom = getLocalBounds().removeFromBottom (110);
        left = getLocalBounds().withWidth (getWidth()-rightWidth-12).withHeight (getHeight()-122);
        right = getLocalBounds().removeFromRight (rightWidth).removeFromTop (left.getHeight()).removeFromBottom (148);
        const auto side = juce::jmin (left.getWidth() - 112, left.getHeight() - 150);
        field = left.withSizeKeepingCentre (side, side).translated (0, -3).toFloat();
        const int x = right.getX(), y = right.getY();
        view.setBounds (139,12,94,28);
        for (int i = 0; i < 4; ++i)
        {
            sliders[i].setBounds (getWidth()*i/4 + 12, bottom.getY()+48, getWidth()/4-24, 37);
            learn[i].setBounds (x+16+i*((rightWidth-26)/4), y+54, (rightWidth-26)/4-6, 30);
            snaps[i].setBounds (left.getCentreX()-190+i*96, left.getBottom()-48, 91, 33);
        }
        link.setBounds (x+rightWidth-120, y+13, 104, 28);
        arm.setBounds (x+16, y+99, 105, 35);
    }

    juce::Rectangle<int> automationArea() const
    {
        return {right.getX(), 0, right.getWidth(), right.getY()-12};
    }

    struct Projection
    {
        float x, y, w, h, height;
        juce::Point<float> operator() (Vec3 p) const
        {
            return { x+w*(p.x+.36f*p.y), y+h*(.52f*p.x-p.y)-height*p.z };
        }
        juce::Point<float> inverse (juce::Point<float> p, float z) const
        {
            const float a=(p.x-x)/w, b=(p.y-y+z*height)/h;
            return { (a+.36f*b)/1.1872f, (.52f*a-b)/1.1872f };
        }
    };
    Projection room() const
    {
        const auto h = (float)(left.getHeight()-134);
        return { (float)left.getCentreX(), 62.f+.72f*h, (float)(left.getWidth()-94)/2.72f, .18f*h, .445f*h };
    }
    juce::Point<float> xy (juce::Point<float> p) const
    {
        if (spatial) return room().inverse (p, raw ("objectZ"));
        return { 2*(p.x-field.getCentreX())/field.getWidth(), 2*(field.getCentreY()-p.y)/field.getHeight() };
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto p = xy (e.position);
        if (std::abs (p.x)>1.07f || std::abs (p.y)>1.07f) return;
        dragging = true;
        for (auto id : { "objectX", "objectY" }) proc.apvts.getParameter (id)->beginChangeGesture();
        mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (!dragging) return;
        auto p = xy (e.position);
        proc.apvts.getParameter ("objectX")->setValueNotifyingHost (clamp01 (.5f+.5f*p.x));
        proc.apvts.getParameter ("objectY")->setValueNotifyingHost (clamp01 (.5f+.5f*p.y));
    }
    void mouseUp (const juce::MouseEvent&) override { finishDrag(); }

    void paint (juce::Graphics& g) override
    {
        drawCard (g, left.toFloat());
        drawCard (g, right.toFloat());
        const auto x = (float) right.getX();
        drawCard (g, bottom.toFloat());
        const float y = (float)right.getY();
        const char* names[] { "X    Left / Right", "Y    Front / Rear", "Z    Height", "S    Size" };
        for (int i=0; i<4; ++i)
        {
            const float start=(float)(getWidth()*i/4), top=(float)bottom.getY();
            if (i>0) { g.setColour (colours::border); g.drawVerticalLine ((int)start,top+18,top+92); }
            drawCaption (g,names[i], {start+19,top+13,195,29}, i==2 ? colours::amber : colours::text,16);
        }
        drawCaption (g, "Logic MIDI", { x+16, y+13, 218, 27 }, colours::text, 16);
        g.setColour (armed ? colours::teal : colours::muted);
        g.setFont (makeFont (13, true));
        g.drawFittedText (status, right.reduced (14,0).withTrimmedLeft (118).withY ((int)y+96).withHeight (40),
                          juce::Justification::centredLeft, 2);
        drawCaption (g,spatial ? "3D room" : "Top view",{18,12,113,28},colours::text,17);
        drawPill (g, {244,14,90,24}, "DRY THRU", colours::fieldDeep, colours::teal, 11);
        const auto anchor = Vec3 { raw ("objectX"), raw ("objectY"), raw ("objectZ") };
        const int motion = proc.activeMotion();
        const float depth = raw ("depth")*.01f;
        const auto v = objectMotion (anchor, motion, proc.live.phase.load(), depth);
        g.setColour (colours::teal);
        g.setFont (makeFont (17, true, true));
        g.drawText ("X " + juce::String (v.x,2) + "    Y " + juce::String (v.y,2) + "    Z " + juce::String (v.z,2),
                    335, 12, left.getWidth()-353, 28, juce::Justification::centredRight);
        const auto c = field.getCentre();
        const float r = field.getWidth()*.5f;
        auto ring = [] (juce::Point<float> p, float radius) { return juce::Rectangle<float> (radius*2,radius*2).withCentre (p); };
        const auto iso = room();
        if (spatial)
        {
            auto segment = [&] (Vec3 a, Vec3 b, float opacity)
            {
                g.setColour (colours::roomWire.withAlpha (opacity));
                g.drawLine ({iso(a),iso(b)},1.1f);
            };
            juce::Path floor;
            floor.startNewSubPath (iso({-1,-1,0}));
            floor.lineTo (iso({1,-1,0})); floor.lineTo (iso({1,1,0})); floor.lineTo (iso({-1,1,0}));
            floor.closeSubPath();
            g.setColour (colours::teal.withAlpha (.07f)); g.fillPath (floor);
            for (int i=-5; i<=5; ++i)
            {
                const float u=(float)i/5.f;
                const float a=i==0 ? .48f : .22f;
                segment ({u,-1,0},{u,1,0},a); segment ({-1,u,0},{1,u,0},a);
                segment ({u,1,0},{u,1,1},.12f); segment ({-1,u,0},{-1,u,1},.12f);
            }
            const auto circle = [&] (Vec3 p, float d) { return juce::Rectangle<float>(d,d).withCentre (iso(p)); };
            for (float a : {-1.f,1.f})
            {
                for (float b : {-1.f,1.f})
                {
                    segment ({a,b,0},{a,b,1},.57f);
                    const Vec3 speaker {a*.65f,b*.65f,1};
                    g.setColour (colours::teal.withAlpha (.18f)); g.fillEllipse (circle(speaker,20));
                    g.setColour (colours::teal); g.fillEllipse (circle(speaker,10));
                }
                for (float z : {0.f,1.f})
                {
                    segment ({-1,a,z},{1,a,z},.65f);
                    segment ({a,-1,z},{a,1,z},.65f);
                }
            }
            for (float radius : {.33f,.66f,1.f})
            {
                juce::Path arc;
                for (int j=0; j<=96; ++j)
                {
                    const float t=(float)j*kPi/48;
                    const auto p=iso({radius*std::cos(t),radius*std::sin(t),0});
                    if (j==0) arc.startNewSubPath(p); else arc.lineTo(p);
                }
                g.setColour (colours::roomWire.withAlpha(.35f)); g.strokePath (arc,juce::PathStrokeType(1.f));
            }
            g.setColour (colours::teal);
            for (float a : {-146.f,-90.f,-32.f,0.f,32.f,90.f,146.f})
                g.drawEllipse (circle (directionFromAngles(a,0),9),2);
            g.setFont (makeFont (14,true)); g.setColour (colours::text);
            auto labelAt = [&] (const char* name, Vec3 p, float dx, float dy)
            {
                g.drawText (name, juce::Rectangle<float>(68,20).withCentre (iso(p).translated(dx,dy)),juce::Justification::centred);
            };
            labelAt ("Front",{0,1,0},-26,-21); labelAt ("Rear",{0,-1,0},0,17);
            labelAt ("L",{-1,0,0},-19,0); labelAt ("R",{1,0,0},19,0);
            g.drawEllipse(circle({0,0,0},20),1.4f);
            g.setColour (colours::amber);
            g.drawLine ({iso(v),iso({v.x,v.y,0})},2);
            g.fillEllipse (circle({v.x,v.y,0},8));
        }
        else
        {
        g.setGradientFill (juce::ColourGradient (colours::fieldGlow, c.x,c.y, colours::fieldDeep, c.x+r*1.3f,c.y,true));
        g.fillRoundedRectangle (field, 9);
        g.setColour (colours::border);
        g.drawRoundedRectangle (field, 9, 1);
        for (int i = -3; i <= 3; ++i)
        {
            const float a = r * .25f * (float)i;
            g.setColour (colours::roomWire.withAlpha (i == 0 ? .65f : .19f));
            g.drawLine (c.x+a,c.y-r,c.x+a,c.y+r);
            g.drawLine (c.x-r,c.y+a,c.x+r,c.y+a);
        }

        g.setColour (colours::roomWire.withAlpha (.48f));
        for (int i = 1; i <= 4; ++i) g.drawEllipse (ring (c, r*.25f*(float)i), 1);
        g.setColour (colours::muted);
        g.setFont (makeFont (13,true,false,.09f));
        const auto label = [&] (const char* str, float dx, float dy)
        {
            g.drawText (str, juce::Rectangle<float> (62,18).withCentre (c + juce::Point<float> (dx,dy)), juce::Justification::centred);
        };
        label ("FRONT",0,-r-15); label ("REAR",0,r+15); label ("L",-r-21,0); label ("R",r+21,0);
        }
        auto project = [&] (Vec3 a) { return spatial ? iso(a) : c + juce::Point<float> (a.x*r, -a.y*r); };
        if (motion > 0)
        {
            g.setColour (colours::teal.withAlpha (.64f));
            for (int i = 0; i < 192; ++i)
                g.fillEllipse (ring (project (objectMotion (anchor, motion, (float)i/192, depth)), 1.6f));
        }
        const auto point = project (v);
        g.setColour (colours::teal.withAlpha (.6f));
        if (!spatial) g.drawLine ({c,point}, 1.5f);
        g.setColour (colours::text);
        g.fillEllipse (ring (project({0,0,0}), 4));
        if (motion>0) { g.setColour (colours::teal); g.drawEllipse (ring(project(anchor),6),1.8f); }
        g.setColour (colours::amber.withAlpha (.16f));
        g.fillEllipse (ring (point, 15 + raw ("size") * .42f));
        g.setColour (colours::amber);
        g.drawEllipse (ring (point, 13), 1.5f);
        g.fillEllipse (ring (point, 8));
        g.setColour (colours::text);
        g.fillEllipse (ring (point, 3));
    }

private:
    void finishDrag()
    {
        if (dragging)
            for (auto id : { "objectX", "objectY" }) proc.apvts.getParameter (id)->endChangeGesture();
        dragging = false;
    }
    float raw (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    Vec3 position (float phase) const
    {
        return objectMotion ({ raw ("objectX"), raw ("objectY"), raw ("objectZ") },
                              proc.activeMotion(), phase, raw ("depth")*.01f);
    }
    bool connect()
    {
        if (! port && ! activePort.expired())
        {
            status = "Close the other Object window first";
            return false;
        }
        if (! port) port = juce::MidiOutput::createNewDevice ("ORBITRA Object");
        if (! port) status = "MIDI unavailable   /   Check CoreMIDI";
        else
        {
            activePort = port;
            link.setButtonText ("PORT ON");
            link.setEnabled (false);
        }
        return port != nullptr;
    }
    void send (int axis, int value)
    {
        port->sendMessageNow (juce::MidiMessage::controllerEvent (1, 20 + axis, value));
    }
    void stop()
    {
        armed = running = false;
        arm.setButtonText ("SEND CC");
        arm.setColour (juce::TextButton::buttonColourId, colours::teal);
        arm.setColour (juce::TextButton::textColourOffId, colours::backgroundTop);
        for (auto& b : learn) b.setEnabled (true);
        status = "Map CCs in Logic, then play in Touch";
    }
    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    AtmosPannerAudioProcessor& proc;
    juce::Rectangle<int> left, right, bottom;
    juce::Rectangle<float> field;
    juce::Slider sliders[4];
    std::unique_ptr<Attachment> attachments[4];
    juce::TextButton snaps[4], learn[4], arm, link, view;
    bool spatial = true;
    juce::String status;
    inline static std::weak_ptr<juce::MidiOutput> activePort;
    std::shared_ptr<juce::MidiOutput> port;
    bool dragging = false, armed = false, running = false;
    unsigned tick = 0;
    double lastTime = 0;
};
}
