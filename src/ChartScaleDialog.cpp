/******************************************************************************
 *
 * Project:  OpenCPN
 * Purpose:  Chart Scale Plugin
 * Author:   Sean D'Epagnier
 *
 ***************************************************************************
 *   Copyright (C) 2015 by Sean D'Epagnier
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 3 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************
 */

#include "ChartScaleDialog.h"
#include "android_dialog.h"

#include <functional>

#include <wx/dcbuffer.h>
#include <wx/display.h>
#include <wx/tokenzr.h>

// Meters per pixel
static const double scales[] = {.5, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384};
static const int STEPS = sizeof scales / sizeof *scales;

static wxColour Blend(const wxColour &a, const wxColour &b, double part)
{
    return wxColour((unsigned char)(a.Red() + (b.Red() - a.Red()) * part),
                    (unsigned char)(a.Green() + (b.Green() - a.Green()) * part),
                    (unsigned char)(a.Blue() + (b.Blue() - a.Blue()) * part));
}

#ifndef OWN_TITLE_ROW
// The same as android_dialog::OnDrag, for a mouse
static void OnDrag(wxWindow *window, std::function<void(const wxPoint&)> start,
                   std::function<void(const wxPoint&)> drag, std::function<void()> end)
{
    wxPoint *from = new wxPoint;
    window->Bind(wxEVT_DESTROY, [from, window](wxWindowDestroyEvent &event) {
        event.Skip();
        if(event.GetEventObject() == window)
            delete from;
    });
    auto down = [=](wxMouseEvent &event) {
        *from = window->ClientToScreen(event.GetPosition());
        if(!window->HasCapture())
            window->CaptureMouse();
        start(*from);
    };
    window->Bind(wxEVT_LEFT_DOWN, down);
    window->Bind(wxEVT_LEFT_DCLICK, down);
    window->Bind(wxEVT_MOTION, [=](wxMouseEvent &event) {
        if(window->HasCapture())
            drag(window->ClientToScreen(event.GetPosition()) - *from);
    });
    window->Bind(wxEVT_LEFT_UP, [=](wxMouseEvent&) {
        if(!window->HasCapture())
            return;
        window->ReleaseMouse();
        end();
    });
}
#else
using android_dialog::OnDrag;
#endif

ChartScaleDialog::ChartScaleDialog( wxWindow *parent, chartscale_pi &plugin, const wxPoint &position )
: wxDialog( parent, wxID_ANY, _("Chart Scale"), position, wxDefaultSize, wxFRAME_NO_TASKBAR | wxBORDER_NONE ),
  m_plugin(plugin), m_scheme(PI_GLOBAL_COLOR_SCHEME_DAY), m_pressed(NONE), m_moved(false),
  m_startLength(0), m_startWidth(0), m_released(0), m_value(5), m_vp(), m_lastppm(0)
{
#ifdef OWN_TITLE_ROW
    m_panel = new android_dialog::TouchControl(this, wxID_ANY);
#else
    m_panel = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxWANTS_CHARS);
    m_panel->SetBackgroundStyle(wxBG_STYLE_PAINT);
#endif
    if(const wxFont *font = GetOCPNScaledFont_PlugIn(_T("Dialog"), 0))
        if(font->IsOk())
            m_panel->SetFont(*font);
    m_panel->Bind(wxEVT_PAINT, &ChartScaleDialog::OnPaint, this);

    OnDrag(m_panel, [this](const wxPoint &at) { Press(at); },
                    [this](const wxPoint &by) { Drag(by); },
                    [this]() { Release(); });
#ifndef OWN_TITLE_ROW
    m_panel->Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) {
        m_pressed = NONE;
        m_panel->Refresh();
    });
#endif
    // Away from the user at the zoom in end of the slider
    m_panel->Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent &event) {
        if(event.GetWheelRotation())
            SetValue(m_value + (event.GetWheelRotation() > 0 ? -1 : 1));
    });
    m_panel->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &event) {
        switch(event.GetKeyCode()) {
        case WXK_UP: case WXK_LEFT: case WXK_PAGEUP: SetValue(m_value - 1); break;
        case WXK_DOWN: case WXK_RIGHT: case WXK_PAGEDOWN: SetValue(m_value + 1); break;
        case WXK_HOME: SetValue(0); break;
        case WXK_END: SetValue(STEPS - 1); break;
        default: event.Skip();
        }
    });
    // Only hidden: the preferences show it again
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Hide(); });
#if wxCHECK_VERSION(3, 1, 3) && !defined(__OCPN__ANDROID__)
    // Moved to a display with another resolution
    Bind(wxEVT_DPI_CHANGED, [this](wxDPIChangedEvent &event) {
        event.Skip();
        CallAfter([this]() { UpdateSettings(); });
    });
#endif

    Arrange();
    Move(0,0);        // workaround for gtk autocentre dialog behavior
    Move(position);
    PutOnScreen(wxRect(position, GetSize()));
    UpdateSettings();
}

// The size on this display of what has this size on a 96 DPI one
int ChartScaleDialog::Px( int dip ) const
{
#ifdef OWN_TITLE_ROW
    return wxRound(dip * android_dialog::ScreenScale());
#elif wxCHECK_VERSION(3, 1, 0)
    return FromDIP(dip);
#else
    return dip;
#endif
}

// OpenCPN's dialog font. On Android a window does not return the font it was
// given.
static wxFont DialogFont( const wxWindow *window )
{
    const wxFont *font = GetOCPNScaledFont_PlugIn(_T("Dialog"), 0);
    return font && font->IsOk() ? *font : window->GetFont();
}

wxSize ChartScaleDialog::Measure( const wxString &text ) const
{
    const wxFont font = DialogFont(m_panel);
    wxSize size;
    wxStringTokenizer lines(text, _T("\n"));
    while(lines.HasMoreTokens()) {
        int x = 0, y = 0;
        m_panel->GetTextExtent(lines.GetNextToken(), &x, &y, NULL, NULL, &font);
        size = wxSize(wxMax(size.x, x), size.y + y);
    }
    return size;
}

wxString ChartScaleDialog::LastLabel() const
{
    // From top to bottom if there is not enough room
    if(m_plugin.GetSettings().vertical && Measure(_("Last")).x + Px(4) > Px(m_plugin.GetSettings().width))
        return _("L\na\ns\nt");
    return _("Last");
}

void ChartScaleDialog::Arrange()
{
    const ChartScaleSettings &s = m_plugin.GetSettings();
#ifdef OWN_TITLE_ROW
    const int title = Px(24), grip = Px(20);
#else
    const int title = Px(18), grip = Px(12);
#endif
    const int thick = Px(s.width), length = Px(s.length);
    const int menu = wxMax(title, wxMin(thick, Px(32)));
    const int top = s.titleBar ? title : 0;
    wxSize last;
    if(s.lastButton)
        last = Measure(LastLabel()) + wxSize(Px(8), Px(8));

    wxSize size;
    int at;
    if(s.vertical) {
        at = top;
        m_menu = wxRect(0, at, thick, menu);                 at += menu;
        m_slider = wxRect(0, at, thick, length);             at += length;
        m_last = wxRect(0, at, thick, last.y);               at += last.y;
        m_grip = wxRect(0, at, thick, grip);                 at += grip;
        size = wxSize(thick, at);
    } else {
        at = 0;
        m_menu = wxRect(at, top, menu, thick);               at += menu;
        m_slider = wxRect(at, top, length, thick);           at += length;
        m_last = wxRect(at, top, last.x, thick);             at += last.x;
        m_grip = wxRect(at, top, grip, thick);               at += grip;
        size = wxSize(at, top + thick);
    }
    m_title = wxRect(0, 0, size.x, top);
    const int x = wxMin(size.x, wxMax(title, Px(24)));
    m_close = wxRect(size.x - x, 0, top ? x : 0, top);

    if(GetClientSize() != size)
        SetClientSize(size);
    m_panel->SetSize(0, 0, size.x, size.y);
    m_panel->Refresh();
}

// The menu button stays where it can be reached, also when a display has been
// disconnected
void ChartScaleDialog::PutOnScreen( wxRect rect )
{
#ifdef OWN_TITLE_ROW
    const wxRect screen = android_dialog::UsableScreen();
#else
    int n = wxDisplay::GetFromPoint(rect.GetPosition() + m_menu.GetPosition() +
                                    wxPoint(m_menu.width / 2, m_menu.height / 2));
    if(n == wxNOT_FOUND)
        n = wxDisplay::GetFromWindow(GetParent());
    const wxRect screen = wxDisplay(n == wxNOT_FOUND ? 0 : n).GetClientArea();
#endif
    // The left and top end first: it has the menu button
    rect.x = wxMax(screen.x, wxMin(rect.x, screen.x + screen.width - rect.width));
    rect.y = wxMax(screen.y, wxMin(rect.y, screen.y + screen.height - rect.height));
    if(rect.GetPosition() != GetPosition())
        Move(rect.GetPosition());
}

void ChartScaleDialog::UpdateSettings()
{
    SetTransparent(255 - m_plugin.GetSettings().transparency*255/100);
    Arrange();
}

void ChartScaleDialog::SetColorScheme( PI_ColorScheme cs )
{
    m_scheme = cs;
    m_panel->Refresh();
}

void ChartScaleDialog::SetVP( PlugIn_ViewPort &vp )
{
    if(!(vp.view_scale_ppm > 0))
        return;

#ifdef OWN_TITLE_ROW
    // OpenCPN can show its own window after this one while it starts
    if(!(m_vp.view_scale_ppm > 0))
        CallAfter([this]() { if(IsShown()) Raise(); });
#endif

    // zero until the first view arrives
    if(m_vp.view_scale_ppm > 0 && m_vp.view_scale_ppm != vp.view_scale_ppm)
        m_lastppm = m_vp.view_scale_ppm;
    m_vp = vp;

    double scale = 1/vp.view_scale_ppm;

    int i;
    for(i=0; i<STEPS-1; i++)
        if(scale < scales[i])
            break;

    if(i > 0 && scales[i] + scales[i-1] > 2*scale)
        i--;

    // do not pull the slider away from the mouse while it is dragged
    if(m_pressed != SLIDER && m_value != i) {
        m_value = i;
        m_panel->Refresh();
    }
}

void ChartScaleDialog::SetValue( int value )
{
    m_value = wxMax(0, wxMin(value, STEPS - 1));
#ifdef OWN_TITLE_ROW
    android_dialog::RepaintNow(m_panel);
#else
    m_panel->Refresh();
    m_panel->Update();
#endif
    if(!(m_vp.view_scale_ppm > 0))
        return; // no view yet

    JumpToPosition(m_vp.clat, m_vp.clon, 1/scales[m_value]);
    if(wxWindow *canvas = GetOCPNCanvasWindow())
        canvas->Refresh();
}

void ChartScaleDialog::JumpToLast()
{
    if(m_lastppm > 0)
        JumpToPosition(m_vp.clat, m_vp.clon, m_lastppm);
}

ChartScaleDialog::Part ChartScaleDialog::PartAt( const wxPoint &at ) const
{
    return m_close.Contains(at) ? CLOSE : m_title.Contains(at) ? TITLE : m_menu.Contains(at) ? MENU :
        m_slider.Contains(at) ? SLIDER : m_last.Contains(at) ? LAST : m_grip.Contains(at) ? GRIP : NONE;
}

void ChartScaleDialog::Press( const wxPoint &at )
{
    m_pressed = PartAt(m_panel->ScreenToClient(at));
    m_moved = false;
    m_pressAt = at;
    m_startRect = GetRect();
    m_startLength = m_plugin.GetSettings().length;
    m_startWidth = m_plugin.GetSettings().width;
    if(m_pressed == SLIDER) {
#ifndef OWN_TITLE_ROW
        m_panel->SetFocus(); // for the keys
#endif
        DragSlider(at);
    } else
        m_panel->Refresh();
}

// The slider jumps to where it is touched and then follows
void ChartScaleDialog::DragSlider( const wxPoint &at )
{
    const wxPoint p = m_panel->ScreenToClient(at) - m_slider.GetPosition();
    const bool vertical = m_plugin.GetSettings().vertical;
    const int knob = Px(12);
    const int way = wxMax(1, (vertical ? m_slider.height : m_slider.width) - knob);
    const int a = wxMax(0, wxMin((vertical ? p.y : p.x) - knob/2, way));
    const int value = ((STEPS - 1) * a + way/2) / way;
    if(!m_moved || value != m_value)
        SetValue(value);
    m_moved = true;
}

void ChartScaleDialog::Drag( const wxPoint &by )
{
    if(m_pressed == NONE)
        return;
    if(m_pressed == SLIDER) {
        DragSlider(m_pressAt + by);
        return;
    }
    // A click or a tap is not always quite steady
    const int slop = Px(5);
    if(abs(by.x) > slop || abs(by.y) > slop)
        m_moved = true;
    if(!m_moved)
        return;
    if(m_pressed == TITLE || m_pressed == MENU) {
        PutOnScreen(wxRect(m_startRect.GetPosition() + by, m_startRect.GetSize()));
    } else if(m_pressed == GRIP) {
        const double px = Px(100) / 100.;
        const bool vertical = m_plugin.GetSettings().vertical;
        const int length = m_startLength + wxRound((vertical ? by.y : by.x) / px);
        const int width = m_startWidth + wxRound((vertical ? by.x : by.y) / px);
        if(length != m_plugin.GetSettings().length || width != m_plugin.GetSettings().width)
            m_plugin.SetSize(length, width);
    }
}

void ChartScaleDialog::Release()
{
    const Part part = m_pressed;
    m_pressed = NONE;
    m_panel->Refresh();
    if(part == NONE || part == SLIDER)
        return;
    if(m_moved) {
        if(part == TITLE || part == MENU || part == GRIP) {
            m_plugin.SetPosition(GetPosition());
            m_plugin.SaveConfig();
        }
        return;
    }
#ifdef OWN_TITLE_ROW
    // One touch can arrive twice, as a touch and as a mouse click
    const wxLongLong now = wxGetLocalTimeMillis();
    if(now - m_released < 300)
        return;
    m_released = now;
#endif
    if(part == MENU)
        m_plugin.PreferencesLater();
    else if(part == LAST)
        JumpToLast();
    else if(part == CLOSE)
        CallAfter([this]() { Close(); });
}

void ChartScaleDialog::OnPaint( wxPaintEvent& )
{
#ifdef OWN_TITLE_ROW
    wxPaintDC dc(m_panel);
#else
    wxAutoBufferedPaintDC dc(m_panel);
#endif
    const ChartScaleSettings &s = m_plugin.GetSettings();
    const wxSize size = m_panel->GetClientSize();

    // OpenCPN's dialog colours, and darker at dusk and at night: this is always
    // beside the chart
    wxColour back, text = *wxBLACK, accent(0, 0x78, 0xd7);
    if(!GetGlobalColor(_T("DILG1"), &back) || !back.IsOk())
        back = wxColour(212, 208, 200);
    const bool dusk = m_scheme == PI_GLOBAL_COLOR_SCHEME_DUSK, night = m_scheme == PI_GLOBAL_COLOR_SCHEME_NIGHT;
    if(dusk || night) {
        back = Blend(back, *wxBLACK, night ? .65 : .4);
        text = Blend(back, *wxWHITE, night ? .4 : .6);
        accent = Blend(accent, *wxBLACK, night ? .6 : .3);
    } else
        back = Blend(back, *wxWHITE, .6);

    dc.SetPen(wxPen(Blend(back, text, .5), wxMax(1, Px(1))));
    dc.SetBrush(wxBrush(back));
    dc.DrawRectangle(0, 0, size.x, size.y);
    dc.SetFont(DialogFont(m_panel));
    dc.SetTextForeground(text);
    dc.SetBackgroundMode(wxBRUSHSTYLE_TRANSPARENT);

    const wxPen line(text, wxMax(1, Px(2)));
    if(s.titleBar) {
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(Blend(back, text, .18)));
        dc.DrawRectangle(m_title);
        const wxSize t = dc.GetTextExtent(GetTitle());
        if(t.x + Px(6) <= m_close.x && t.y <= m_title.height)
            dc.DrawText(GetTitle(), Px(4), (m_title.height - t.y) / 2);
        dc.SetPen(line);
        const int r = Px(4);
        const wxPoint c(m_close.x + m_close.width/2, m_close.y + m_close.height/2);
        dc.DrawLine(c.x - r, c.y - r, c.x + r + 1, c.y + r + 1);
        dc.DrawLine(c.x - r, c.y + r, c.x + r + 1, c.y - r - 1);
    }

    dc.SetPen(*wxTRANSPARENT_PEN);
    if(m_pressed == MENU || m_pressed == LAST) {
        dc.SetBrush(wxBrush(Blend(back, text, .25)));
        dc.DrawRectangle(m_pressed == MENU ? m_menu : m_last);
    }

    // The menu button
    {
        const int w = wxMax(Px(10), wxMin(m_menu.width, m_menu.height) * 55 / 100), thick = wxMax(1, Px(2));
        const int gap = wxMax(Px(4), w * 2/5);
        const wxPoint c(m_menu.x + m_menu.width/2, m_menu.y + m_menu.height/2);
        dc.SetBrush(wxBrush(text));
        for(int i=-1; i<=1; i++)
            dc.DrawRectangle(c.x - w/2, c.y + i*gap - thick/2, w, thick);
    }

    // The slider: a mark for each scale, the groove, and the knob
    {
        const int knob = Px(12), groove = wxMax(Px(4), Px(s.width) / 7), thick = Px(s.width);
        const int way = (s.vertical ? m_slider.height : m_slider.width) - knob;
        const int half = wxMin(thick * 2/5, Px(22)), mark = wxMax(1, Px(1));
        // Along the slider from a, and across it with this size
        auto bar = [&](int a, int along, int across, double round) {
            const int b = (thick - across) / 2;
            const wxRect r = s.vertical ? wxRect(m_slider.x + b, m_slider.y + a, across, along)
                                        : wxRect(m_slider.x + a, m_slider.y + b, along, across);
            if(round > 0)
                dc.DrawRoundedRectangle(r, round);
            else
                dc.DrawRectangle(r);
        };
        dc.SetBrush(wxBrush(Blend(back, text, .45)));
        if(way > 3 * STEPS)
            for(int i=0; i<STEPS; i++)
                bar(knob/2 + way * i / (STEPS - 1) - mark/2, mark, 2*half - Px(4), 0);
        dc.SetBrush(wxBrush(Blend(back, text, .35)));
        bar(knob/2, wxMax(1, way), groove, groove/2.);
        const int at = wxMax(0, way) * m_value / (STEPS - 1);
        dc.SetBrush(wxBrush(accent));
        bar(at, knob, 2*half, Px(3));
    }

    if(s.lastButton) {
        dc.SetTextForeground(m_lastppm > 0 ? text : Blend(back, text, .5));
        dc.DrawLabel(LastLabel(), m_last, wxALIGN_CENTER);
    }

    // The corner for resizing
    dc.SetPen(wxPen(Blend(back, text, .6), wxMax(1, Px(1))));
    const int g = wxMin(wxMin(m_grip.width, m_grip.height), Px(20)) - Px(2);
    const wxPoint c(m_grip.x + m_grip.width - Px(2), m_grip.y + m_grip.height - Px(2));
    for(int i=1; i<=3; i++)
        dc.DrawLine(c.x - g*i/3, c.y, c.x, c.y - g*i/3);
}
