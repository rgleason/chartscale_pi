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

#ifndef _CHARTSCALEPI_H_
#define _CHARTSCALEPI_H_

#include <wx/wx.h>
#include <wx/fileconf.h>
#include <wx/weakref.h>

#include "version.h"
#include "ocpn_plugin.h"

#define ABOUT_AUTHOR_URL "http://seandepagnier.users.sourceforge.net"

class ChartScaleDialog;
class PreferencesDialog;

// What can be set in the preferences. Sizes are for a 96 DPI display, and are
// scaled to the real one.
struct ChartScaleSettings
{
    enum { MAX_TRANSPARENCY = 80, MIN_LENGTH = 20, MAX_LENGTH = 500, MIN_WIDTH = 16, MAX_WIDTH = 100 };

    int transparency; // percent
    int length, width;
    bool vertical, titleBar, lastButton;

    void Limit();
};

class chartscale_pi : public wxEvtHandler, public opencpn_plugin_118
{
public:
    chartscale_pi( void *ppimgr );
    ~chartscale_pi();

//  The required PlugIn Methods
    int Init( void );
    bool DeInit( void );

    int GetAPIVersionMajor();
    int GetAPIVersionMinor();
    int GetPlugInVersionMajor();
    int GetPlugInVersionMinor();
    int GetPlugInVersionPatch();
    int GetPlugInVersionPost();
    wxBitmap *GetPlugInBitmap();
    wxString GetCommonName();
    wxString GetShortDescription();
    wxString GetLongDescription();

    void SetCurrentViewPort(PlugIn_ViewPort &vp);

    void ShowPreferencesDialog( wxWindow* parent );
    void SetColorScheme(PI_ColorScheme cs);

//  For the windows of the plugin
    const ChartScaleSettings &GetSettings() const { return m_settings; }
    void Apply(const ChartScaleSettings &settings); // shows them at once
    void SetSize(int length, int width);            // the user has resized the scale
    void SetPosition(const wxPoint &position);      // ... or has moved it
    void PreferencesLater();                        // the menu button
    bool SaveConfig( void );

private:
    bool LoadConfig( void );
    void ShowScale();

    // Both belong to a window of OpenCPN, which can destroy them
    wxWeakRef<wxDialog> m_scaleWindow, m_preferencesWindow;
    ChartScaleDialog *Scale() const;
    PreferencesDialog *Preferences() const;

    bool m_active; // between Init and DeInit
    PI_ColorScheme m_scheme;
    ChartScaleSettings m_settings;
    wxPoint m_position;
    wxBitmap m_panelBitmap;
};

#endif
