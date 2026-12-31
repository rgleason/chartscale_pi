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

#ifndef _PREFERENCESDIALOG_H_
#define _PREFERENCESDIALOG_H_

#include <wx/wx.h>
#include <wx/spinctrl.h>

#include "chartscale_pi.h"
#include "touch_controls.h"

// Every change is shown on the scale at once. Cancel and the X undo them.
class PreferencesDialog : public wxDialog
{
public:
    PreferencesDialog( wxWindow *parent, chartscale_pi &plugin );

    void ShowSize( const ChartScaleSettings &settings ); // changed with the mouse
    void UpdateColours();

private:
#ifdef OWN_TITLE_ROW
    typedef android_dialog::TouchSlider Slider;
    typedef android_dialog::TouchNumber Number;
    typedef android_dialog::TouchCheck Check;
    android_dialog::TitleRow *m_header;
#else
    typedef wxSlider Slider;
    typedef wxSpinCtrl Number;
    typedef wxCheckBox Check;
#endif
    Slider *NewSlider( wxWindow *parent, int value, int min, int max );
    Number *NewNumber( wxWindow *parent, int value, int min, int max );
    void Changed();
    void Finish( bool ok );

    chartscale_pi &m_plugin;
    const ChartScaleSettings m_before;
    Slider *m_transparency;
    wxChoice *m_orientation;
    Number *m_length, *m_width;
    Check *m_titleBar, *m_lastButton;
};

#endif
