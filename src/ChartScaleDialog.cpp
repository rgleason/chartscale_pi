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

#include "ChartScaleUI.h"
#include "chartscale_pi.h"
#include "ChartScaleDialog.h"
#include "DpiCompat.h"

static double scales[] = {.5, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384};
                          

ChartScaleDialog::ChartScaleDialog( wxWindow *parent, chartscale_pi &_chartscale_pi, wxPoint position,
                                    int size, int transparency, long style, long orientation, bool lastbutton )
: ChartScaleDialogBase( parent, wxID_ANY, _("Chart Scale"), position, wxDefaultSize, style ),
  m_chartscale_pi(_chartscale_pi), m_vp(), m_lastppm(0)
{
    wxFlexGridSizer *fgSizer = new wxFlexGridSizer( orientation != wxSL_VERTICAL,
                                                    orientation == wxSL_VERTICAL, 0, 0 );
    fgSizer->AddGrowableCol( 0 );
    fgSizer->AddGrowableRow( 0 );
    fgSizer->SetFlexibleDirection( wxBOTH );
    fgSizer->SetNonFlexibleGrowMode( wxFLEX_GROWMODE_SPECIFIED );
	
    this->SetSizer( fgSizer );
    this->Layout();
    fgSizer->Fit( this );

    // the size setting is for a 96 DPI display, the thickness is up to the platform
    size = ScaleFromDIP(this, size);
    m_sScale = new wxSlider(this, wxID_ANY, 5, 0, sizeof scales / sizeof *scales-1, wxDefaultPosition,
                            orientation == wxSL_VERTICAL ? wxSize(-1, size) : wxSize(size, -1), orientation );
    fgSizer->Add( m_sScale, 0, wxALL|wxEXPAND, 5);
    if(lastbutton) {
        wxButton *bLast = new wxButton( this, wxID_ANY, orientation == wxSL_VERTICAL ? _("L\na\ns\nt") : _("Last"),
                                        wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
        fgSizer->Add( bLast, 0, wxALIGN_CENTER, 0);
        bLast->Connect( wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler( ChartScaleDialog::OnLast ), NULL, this );
    }
    fgSizer->Fit( this );
    m_sScale->Connect( wxEVT_SCROLL_TOP, wxScrollEventHandler( ChartScaleDialog::OnScale ), NULL, this );
    m_sScale->Connect( wxEVT_SCROLL_BOTTOM, wxScrollEventHandler( ChartScaleDialog::OnScale ), NULL, this );
    m_sScale->Connect( wxEVT_SCROLL_LINEUP, wxScrollEventHandler( ChartScaleDialog::OnScale ), NULL, this );
    m_sScale->Connect( wxEVT_SCROLL_LINEDOWN, wxScrollEventHandler( ChartScaleDialog::OnScale ), NULL, this );
    m_sScale->Connect( wxEVT_SCROLL_PAGEUP, wxScrollEventHandler( ChartScaleDialog::OnScale ), NULL, this );
    m_sScale->Connect( wxEVT_SCROLL_PAGEDOWN, wxScrollEventHandler( ChartScaleDialog::OnScale ), NULL, this );
    m_sScale->Connect( wxEVT_SCROLL_THUMBTRACK, wxScrollEventHandler( ChartScaleDialog::OnScale ), NULL, this );
    m_sScale->Connect( wxEVT_SCROLL_THUMBRELEASE, wxScrollEventHandler( ChartScaleDialog::OnScale ), NULL, this );
    m_sScale->Connect( wxEVT_SCROLL_CHANGED, wxScrollEventHandler( ChartScaleDialog::OnScale ), NULL, this );

    m_sScale->Connect( wxEVT_LEFT_DOWN, wxMouseEventHandler( ChartScaleDialog::OnScaleMouse ), NULL, this );
    m_sScale->Connect( wxEVT_LEFT_DCLICK, wxMouseEventHandler( ChartScaleDialog::OnScaleMouse ), NULL, this );
    m_sScale->Connect( wxEVT_MOTION, wxMouseEventHandler( ChartScaleDialog::OnScaleMouse ), NULL, this );
    m_sScale->Connect( wxEVT_LEFT_UP, wxMouseEventHandler( ChartScaleDialog::OnScaleMouse ), NULL, this );
    m_sScale->Connect( wxEVT_MOUSE_CAPTURE_LOST,
                       wxMouseCaptureLostEventHandler( ChartScaleDialog::OnScaleCaptureLost ), NULL, this );

    SetTransparent(255 - transparency*255/100);
    Move(0,0);        // workaround for gtk autocentre dialog behavior
    Move(position);
    Show();
}

void ChartScaleDialog::SetVP( PlugIn_ViewPort &vp )
{
    if(!(vp.view_scale_ppm > 0))
        return;

    // zero until the first view arrives
    if(m_vp.view_scale_ppm > 0 && m_vp.view_scale_ppm != vp.view_scale_ppm)
        m_lastppm = m_vp.view_scale_ppm;
    m_vp = vp;

    double scale = 1/vp.view_scale_ppm;
    
    int i;
    for(i=0; i<(int)(sizeof scales / sizeof *scales)-1; i++)
        if(scale < scales[i])
            break;

    if(i > 0 && scales[i] + scales[i-1] > 2*scale)
        i--;

    // do not pull the slider away from the mouse while it is dragged
    if(!m_sScale->HasCapture())
        m_sScale->SetValue(i);
}

void ChartScaleDialog::ApplyScale()
{
    if(!(m_vp.view_scale_ppm > 0))
        return; // no view yet

    double scale = scales[m_sScale->GetValue()];
    JumpToPosition(m_vp.clat, m_vp.clon, 1/scale);
    GetOCPNCanvasWindow()->Refresh(true);
}

void ChartScaleDialog::OnScale( wxScrollEvent& event )
{
    ApplyScale();
}

// The slider jumps to where it is clicked and then follows the mouse
void ChartScaleDialog::OnScaleMouse( wxMouseEvent& event )
{
    if(event.LeftUp()) {
        if(m_sScale->HasCapture())
            m_sScale->ReleaseMouse();
        return;
    }

    bool down = event.LeftDown() || event.LeftDClick();
    if(!down && !m_sScale->HasCapture()) {
        event.Skip();
        return;
    }

    if(down) {
        m_sScale->SetFocus();
        if(!m_sScale->HasCapture())
            m_sScale->CaptureMouse();
    }

    wxPoint p = event.GetPosition();
    wxSize s = m_sScale->GetSize();
    bool vertical = m_sScale->HasFlag(wxSL_VERTICAL);

    // the thumb does not reach the ends of the control
    int margin = ScaleFromDIP(m_sScale, 13);
    int a = (vertical ? p.y : p.x) - margin;
    int b = wxMax(1, (vertical ? s.y : s.x) - 2*margin);
    a = wxMin(wxMax(a, 0), b);

    int value = (m_sScale->GetMax() * a + b/2) / b;
    if(down || value != m_sScale->GetValue()) {
        m_sScale->SetValue(value);
        ApplyScale();
    }
}

void ChartScaleDialog::OnScaleCaptureLost( wxMouseCaptureLostEvent& event )
{
    // nothing to undo, but wx requires this to be handled
}

void ChartScaleDialog::OnLast( wxCommandEvent& event )
{
    if(m_lastppm > 0)
        JumpToPosition(m_vp.clat, m_vp.clon, m_lastppm);
}
