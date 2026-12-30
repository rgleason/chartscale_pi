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

#include "PreferencesDialog.h"

#include <wx/display.h>
#include <wx/scrolwin.h>

PreferencesDialog::PreferencesDialog( wxWindow *parent, chartscale_pi &plugin )
    : wxDialog( parent, wxID_ANY, _("Chart Scale Preferences"), wxDefaultPosition, wxDefaultSize,
                wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER ),
      m_plugin(plugin), m_before(plugin.GetSettings())
{
    const ChartScaleSettings &s = m_before;
#ifdef OWN_TITLE_ROW
    const int border = wxMax(2, android_dialog::LineHeight() / 6);
    android_dialog::ScrolledPage *scrolled = new android_dialog::ScrolledPage(this);
    wxWindow *page = scrolled->Contents();
#else
    if(const wxFont *font = GetOCPNScaledFont_PlugIn(_T("Dialog"), 0))
        if(font->IsOk())
            SetFont(*font);
#if wxCHECK_VERSION(3, 1, 0)
    const int border = FromDIP(5);
#else
    const int border = 5;
#endif
    wxScrolledWindow *page = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                                  wxHSCROLL | wxVSCROLL | wxTAB_TRAVERSAL);
    page->SetScrollRate(2*border, 2*border);
#endif

    wxFlexGridSizer *grid = new wxFlexGridSizer( 0, 2, 0, 0 );
    grid->AddGrowableCol( 1 );
    auto row = [&](const wxString &label, wxWindow *control, bool wide) {
        grid->Add( new wxStaticText( page, wxID_ANY, label ), 0, wxALL|wxALIGN_CENTER_VERTICAL, border );
        grid->Add( control, 0, wxALL|(wide ? wxEXPAND : wxALIGN_CENTER_VERTICAL), border );
    };
    m_transparency = NewSlider( page, s.transparency, 0, ChartScaleSettings::MAX_TRANSPARENCY );
    row( _("Transparency"), m_transparency, true );

    wxArrayString choices;
    choices.Add( _("Vertical") );
    choices.Add( _("Horizontal") );
    m_orientation = new wxChoice( page, wxID_ANY, wxDefaultPosition, wxDefaultSize, choices );
    m_orientation->SetSelection( s.vertical ? 0 : 1 );
    row( _("Orientation"), m_orientation, false );

    m_length = NewNumber( page, s.length, ChartScaleSettings::MIN_LENGTH, ChartScaleSettings::MAX_LENGTH );
    row( _("Size"), m_length, false );
    m_width = NewNumber( page, s.width, ChartScaleSettings::MIN_WIDTH, ChartScaleSettings::MAX_WIDTH );
    row( _("Width"), m_width, false );

    m_titleBar = new wxCheckBox( page, wxID_ANY, _("Show Title Bar") );
    m_titleBar->SetValue( s.titleBar );
    m_lastButton = new wxCheckBox( page, wxID_ANY, _("Last Button") );
    m_lastButton->SetValue( s.lastButton );

    wxBoxSizer *contents = new wxBoxSizer( wxVERTICAL );
    contents->Add( grid, 0, wxEXPAND );
    contents->Add( m_titleBar, 0, wxALL, border );
    contents->Add( m_lastButton, 0, wxALL, border );
    page->SetSizer( contents );

    wxStdDialogButtonSizer *buttons = new wxStdDialogButtonSizer();
    wxButton *ok = new wxButton( this, wxID_OK );
    ok->SetDefault();
    buttons->AddButton( ok );
    buttons->AddButton( new wxButton( this, wxID_CANCEL ) );
    buttons->Realize();
    wxButton *about = new wxButton( this, wxID_ABOUT, _("About Author") );
    buttons->Insert( 0, about, 0, wxALIGN_CENTER_VERTICAL|wxLEFT|wxRIGHT, border );

    wxBoxSizer *all = new wxBoxSizer( wxVERTICAL );
#ifdef OWN_TITLE_ROW
    all->Add( scrolled, 1, wxEXPAND );
#else
    all->Add( page, 1, wxEXPAND|wxALL, border );
#endif
    all->Add( buttons, 0, wxEXPAND|wxBOTTOM, border );
    SetSizer( all );

    m_transparency->Bind( wxEVT_SLIDER, [this](wxCommandEvent&) { Changed(); } );
    m_orientation->Bind( wxEVT_CHOICE, [this](wxCommandEvent&) { Changed(); } );
    m_length->Bind( wxEVT_SPINCTRL, [this](wxSpinEvent&) { Changed(); } );
    m_width->Bind( wxEVT_SPINCTRL, [this](wxSpinEvent&) { Changed(); } );
    m_titleBar->Bind( wxEVT_CHECKBOX, [this](wxCommandEvent&) { Changed(); } );
    m_lastButton->Bind( wxEVT_CHECKBOX, [this](wxCommandEvent&) { Changed(); } );
    about->Bind( wxEVT_BUTTON, [](wxCommandEvent&) { wxLaunchDefaultBrowser(_T(ABOUT_AUTHOR_URL)); } );
    Bind( wxEVT_BUTTON, [this](wxCommandEvent&) { Finish(true); }, wxID_OK );
    Bind( wxEVT_BUTTON, [this](wxCommandEvent&) { Finish(false); }, wxID_CANCEL );
    Bind( wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Finish(false); } );

#ifdef OWN_TITLE_ROW
    m_header = android_dialog::SetUpDialog( this, {scrolled} );
#else
    // As large as the contents, or as the display allows
    page->SetMinSize( contents->CalcMin() );
    wxSize size = ClientToWindowSize( all->CalcMin() );
    page->SetMinSize( wxSize(1, 1) );
    int n = wxDisplay::GetFromWindow( parent );
    const wxRect screen = wxDisplay( n == wxNOT_FOUND ? 0 : n ).GetClientArea();
    size.DecTo( screen.GetSize() );
    SetMinSize( wxSize(size.x, wxMin(size.y, 60*border/2)) );
    SetSize( size );
    Layout();
    page->FitInside();
    CentreOnParent();
    UpdateColours();
#endif
}

PreferencesDialog::Slider *PreferencesDialog::NewSlider( wxWindow *parent, int value, int min, int max )
{
#ifdef OWN_TITLE_ROW
    return new Slider( parent, wxID_ANY, value, min, max );
#else
    Slider *slider = new Slider( parent, wxID_ANY, value, min, max );
#if wxCHECK_VERSION(3, 1, 0)
    slider->SetMinSize( FromDIP(wxSize(180, -1)) );
#else
    slider->SetMinSize( wxSize(180, -1) );
#endif
    return slider;
#endif
}

PreferencesDialog::Number *PreferencesDialog::NewNumber( wxWindow *parent, int value, int min, int max )
{
#ifdef OWN_TITLE_ROW
    return new Number( parent, wxID_ANY, value, min, max );
#else
    return new Number( parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                       wxSP_ARROW_KEYS, min, max, value );
#endif
}

void PreferencesDialog::ShowSize( const ChartScaleSettings &settings )
{
    m_length->SetValue( settings.length );
    m_width->SetValue( settings.width );
}

void PreferencesDialog::UpdateColours()
{
#ifdef OWN_TITLE_ROW
    android_dialog::StyleControls( this );
    m_header->SetColours();
#else
    DimeWindow( this );
#endif
    Refresh();
}

void PreferencesDialog::Changed()
{
    ChartScaleSettings s;
    s.transparency = m_transparency->GetValue();
    s.vertical = m_orientation->GetSelection() != 1;
    s.length = m_length->GetValue();
    s.width = m_width->GetValue();
    s.titleBar = m_titleBar->GetValue();
    s.lastButton = m_lastButton->GetValue();
    m_plugin.Apply( s );
}

void PreferencesDialog::Finish( bool ok )
{
    if(ok) {
        Changed(); // a number that has just been typed
        m_plugin.SaveConfig();
    } else
        m_plugin.Apply( m_before );
    Hide();
    Destroy();
}
