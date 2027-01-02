/*******************************************************

 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation; either version 2 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 ********************************************************/

#pragma once

#include <wx/window.h>

// Set the tooltip of a widget, or remove it if tip is empty, but only if the
// text changes. Return true if the tooltip has been changed.
//
// Use this function in event handlers which are called frequently, e.g., on
// mouse move: in wxMSW, wxListCtrl re-applies its extended styles whenever the
// tooltip is set or removed, which repaints the entire list (see #8704).
inline bool mmUpdateToolTip(wxWindow* widget, const wxString& tip)
{
    if (tip == widget->GetToolTipText())
        return false;

    if (tip.empty())
        widget->UnsetToolTip();
    else
        widget->SetToolTip(tip);
    return true;
}
