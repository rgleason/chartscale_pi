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

#include <wx/wx.h>
#include <wx/filename.h>

#include "chartscale_pi.h"
#include "ChartScaleDialog.h"
#include "PreferencesDialog.h"
#include "icons.h"

// the class factories, used to create and destroy instances of the PlugIn

extern "C" DECL_EXP opencpn_plugin* create_pi(void *ppimgr)
{
    return new chartscale_pi(ppimgr);
}

extern "C" DECL_EXP void destroy_pi(opencpn_plugin* p)
{
    delete p;
}

static int Between(int low, int value, int high)
{
    return wxMax(low, wxMin(value, high));
}

void ChartScaleSettings::Limit()
{
    transparency = Between(0, transparency, MAX_TRANSPARENCY);
    length = Between(MIN_LENGTH, length, MAX_LENGTH);
    width = Between(MIN_WIDTH, width, MAX_WIDTH);
}

// OpenCPN unloads the plugin right after DeInit, so nothing of it may be left:
// not a window, not an event that waits, and not a captured mouse.
static void DeleteNow(wxWindow *window)
{
    if(!window)
        return;
    for(wxWindow *w = wxWindow::GetCapture(); w; w = w->GetParent())
        if(w == window) {
            wxWindow::GetCapture()->ReleaseMouse();
            break;
        }
    window->Hide();
    delete window;
}

//-----------------------------------------------------------------------------
//
//    Chartscale PlugIn Implementation
//
//-----------------------------------------------------------------------------

chartscale_pi::chartscale_pi(void *ppimgr)
    : opencpn_plugin_118(ppimgr), m_active(false), m_scheme(PI_GLOBAL_COLOR_SCHEME_DAY)
{
}

chartscale_pi::~chartscale_pi()
{
    if(m_active)
        DeInit();
}

ChartScaleDialog *chartscale_pi::Scale() const
{
    return static_cast<ChartScaleDialog *>(m_scaleWindow.get());
}

PreferencesDialog *chartscale_pi::Preferences() const
{
    return static_cast<PreferencesDialog *>(m_preferencesWindow.get());
}

int chartscale_pi::Init(void)
{
    AddLocaleCatalog( _T("opencpn-chartscale_pi") );

    LoadConfig();
    m_active = true;
    ShowScale();

    return (WANTS_CONFIG              |
            WANTS_ONPAINT_VIEWPORT    |
            WANTS_PREFERENCES
            );
}

bool chartscale_pi::DeInit(void)
{
    if(!m_active)
        return true;
    SaveConfig();
    m_active = false;

    DeletePendingEvents();
    DeleteNow(m_preferencesWindow);
    DeleteNow(m_scaleWindow);
#ifdef OWN_TITLE_ROW
    android_dialog::ReleaseTouch();
#endif

    return true;
}

void chartscale_pi::ShowScale()
{
    wxWindow *canvas = GetOCPNCanvasWindow();
    if(!canvas)
        return;
    if(!m_scaleWindow) {
        // Not a child of the chart window: OpenCPN can destroy that one, for
        // instance when the number of charts is changed
        m_scaleWindow = new ChartScaleDialog(wxGetTopLevelParent(canvas), *this, m_position);
        Scale()->SetColorScheme(m_scheme);
        // it gets its view when the chart is drawn
        canvas->Refresh();
    }
    if(!m_scaleWindow->IsShown()) {
#ifdef OWN_TITLE_ROW
        // Android's wxWidgets has no ShowWithoutActivating(): it does nothing
        m_scaleWindow->Show();
#else
        m_scaleWindow->ShowWithoutActivating();
#endif
    }
#ifdef OWN_TITLE_ROW
    m_scaleWindow->Raise();
#endif
}

int chartscale_pi::GetAPIVersionMajor()
{
    return OCPN_API_VERSION_MAJOR;
}

int chartscale_pi::GetAPIVersionMinor()
{
    return OCPN_API_VERSION_MINOR;
}

int chartscale_pi::GetPlugInVersionMajor()
{
    return PLUGIN_VERSION_MAJOR;
}

int chartscale_pi::GetPlugInVersionMinor()
{
    return PLUGIN_VERSION_MINOR;
}

int chartscale_pi::GetPlugInVersionPatch()
{
    return PLUGIN_VERSION_PATCH;
}

int chartscale_pi::GetPlugInVersionPost()
{
    return PLUGIN_VERSION_TWEAK;
}

// OpenCPN shows this in its plugin list, also before Init() and for a disabled
// plugin: at about 40 pixels on a desktop, and at more than 100 on a phone. The
// SVG is drawn large enough to be scaled down only. Never an invalid bitmap:
// Android crashes on it.
wxBitmap *chartscale_pi::GetPlugInBitmap()
{
    if(!m_panelBitmap.IsOk()) {
        wxFileName icon( GetPluginDataDir("chartscale_pi"), _T("chartscale.svg") );
        icon.AppendDir( _T("data") );
        if(icon.FileExists())
            m_panelBitmap = GetBitmapFromSVGFile(icon.GetFullPath(), 128, 128);
        if(!m_panelBitmap.IsOk()) {
            initialize_images();
            m_panelBitmap = *_img_chartscale;
            delete _img_chartscale;
            _img_chartscale = NULL;
        }
    }
    return &m_panelBitmap;
}

wxString chartscale_pi::GetCommonName()
{
    return _T(PLUGIN_COMMON_NAME);
}

wxString chartscale_pi::GetShortDescription()
{
    return _(PLUGIN_SHORT_DESCRIPTION);
}

wxString chartscale_pi::GetLongDescription()
{
    return _(PLUGIN_LONG_DESCRIPTION);
}

void chartscale_pi::SetCurrentViewPort(PlugIn_ViewPort &vp)
{
    if(m_active && m_scaleWindow)
        Scale()->SetVP(vp);
}

// Not a modal dialog. While one is open this function would not have returned,
// and OpenCPN would crash if it unloads the plugin then: when the plugin is
// disabled, or when OpenCPN is closed.
void chartscale_pi::ShowPreferencesDialog( wxWindow* parent )
{
    if(!m_active)
        return;
    if(!parent)
        parent = GetOCPNCanvasWindow();
    if(!parent)
        return;
    parent = wxGetTopLevelParent(parent);

    // Also after the scale has been closed with its X
    ShowScale();

    // In front of the window it was asked from. With the chart as its parent it
    // could be behind the options.
    if(m_preferencesWindow && m_preferencesWindow->GetParent() != parent)
        DeleteNow(m_preferencesWindow);
    if(!m_preferencesWindow)
        m_preferencesWindow = new PreferencesDialog(parent, *this);
    m_preferencesWindow->Show();
    m_preferencesWindow->Raise();
}

void chartscale_pi::PreferencesLater()
{
    // Not inside the event of the button
    CallAfter([this]() { ShowPreferencesDialog(NULL); });
}

void chartscale_pi::SetColorScheme(PI_ColorScheme cs)
{
    m_scheme = cs;
    if(m_scaleWindow)
        Scale()->SetColorScheme(cs);
    if(m_preferencesWindow)
        Preferences()->UpdateColours();
}

void chartscale_pi::Apply(const ChartScaleSettings &settings)
{
    m_settings = settings;
    m_settings.Limit();
    if(m_scaleWindow)
        Scale()->UpdateSettings();
}

void chartscale_pi::SetSize(int length, int width)
{
    m_settings.length = length;
    m_settings.width = width;
    m_settings.Limit();
    if(m_scaleWindow)
        Scale()->UpdateSettings();
    if(m_preferencesWindow)
        Preferences()->ShowSize(m_settings);
}

void chartscale_pi::SetPosition(const wxPoint &position)
{
    m_position = position;
}

bool chartscale_pi::LoadConfig(void)
{
#ifdef __OCPN__ANDROID__
    const int width = 44; // for a finger
#else
    const int width = 28;
#endif
    m_settings.transparency = 20;
    m_settings.length = 180;
    m_settings.width = width;
    m_settings.vertical = true;
    m_settings.titleBar = true;
    m_settings.lastButton = false;
    m_position = wxPoint(0, 100);

    wxFileConfig *pConf = GetOCPNConfigObject();
    if(!pConf)
        return false;

    pConf->SetPath( _T("/PlugIns/ChartScale") );

    long style, orientation;
    pConf->Read( _T("Transparency"), &m_settings.transparency, 20 );
    pConf->Read( _T("Size"), &m_settings.length, 180 );
    pConf->Read( _T("Width"), &m_settings.width, width );
    pConf->Read( _T("Style"), &style, wxCAPTION );
    pConf->Read( _T("Orientation"), &orientation, wxSL_VERTICAL );
    pConf->Read( _T("LastButton"), &m_settings.lastButton, false );
    pConf->Read( _T("XPosition"), &m_position.x, 0 );
    pConf->Read( _T("YPosition"), &m_position.y, 100 );
    m_settings.titleBar = style != 0;
    m_settings.vertical = orientation != wxSL_HORIZONTAL;
    m_settings.Limit();

    return true;
}

bool chartscale_pi::SaveConfig(void)
{
    wxFileConfig *pConf = GetOCPNConfigObject();
    if(!m_active || !pConf)
        return false;

    pConf->SetPath( _T("/PlugIns/ChartScale") );

    pConf->Write( _T("Transparency"), m_settings.transparency );
    pConf->Write( _T("Size"), m_settings.length );
    pConf->Write( _T("Width"), m_settings.width );
    pConf->Write( _T("Style"), (long)(m_settings.titleBar ? wxCAPTION : 0) );
    pConf->Write( _T("Orientation"), (long)(m_settings.vertical ? wxSL_VERTICAL : wxSL_HORIZONTAL) );
    pConf->Write( _T("LastButton"), m_settings.lastButton );
    pConf->Write( _T("XPosition"), m_position.x );
    pConf->Write( _T("YPosition"), m_position.y );

    return true;
}
