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

#ifndef _CHARTSCALEDIALOG_H_
#define _CHARTSCALEDIALOG_H_

#include <wx/wx.h>

#include "chartscale_pi.h"

// The scale beside the chart: a menu button for the preferences at its top or
// left end, a slider, a button for the previous scale and a corner for resizing.
// All of it is drawn by the plugin, the title bar too, so that it follows the
// colour scheme and the display, and can be used with a finger on Android.
class ChartScaleDialog : public wxDialog
{
public:
    ChartScaleDialog( wxWindow *parent, chartscale_pi &plugin, const wxPoint &position );

    void SetVP( PlugIn_ViewPort &vp );
    void UpdateSettings(); // they have changed
    void SetColorScheme( PI_ColorScheme cs );

private:
    enum Part { NONE, TITLE, CLOSE, MENU, SLIDER, LAST, GRIP };

    int Px( int dip ) const;
    void Arrange();
    void PutOnScreen( wxRect rect );
    wxSize Measure( const wxString &text ) const;
    wxString LastLabel() const;
    Part PartAt( const wxPoint &at ) const;

    void Press( const wxPoint &at );  // on the screen
    void Drag( const wxPoint &by );
    void Release();
    void DragSlider( const wxPoint &at );
    void SetValue( int value );       // by the user: changes the chart
    void JumpToLast();
    void OnPaint( wxPaintEvent& event );

    chartscale_pi &m_plugin;
    wxPanel *m_panel;
    wxRect m_title, m_close, m_menu, m_slider, m_last, m_grip;
    PI_ColorScheme m_scheme;

    Part m_pressed;
    bool m_moved;
    wxPoint m_pressAt;
    wxRect m_startRect;
    int m_startLength, m_startWidth;
    wxLongLong m_released;

    int m_value;
    PlugIn_ViewPort m_vp;
    double m_lastppm;
};

#endif
