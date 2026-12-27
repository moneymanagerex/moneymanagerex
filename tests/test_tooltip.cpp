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

// Regression test for #8704: moving the mouse over the budget list must not
// touch the tooltip, and thus must not repaint the list, unless the tooltip
// text changes.

#include <wx/wx.h>
#include <wx/listctrl.h>
#ifdef __WXMSW__
#include <wx/msw/wrapwin.h>
#endif

#include <cstdio>

#include "util/mmUpdateToolTip.h"

static int s_failed = 0;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            ++s_failed; \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

// Virtual list which counts how often its tooltip is replaced
class TestList : public wxListCtrl
{
public:
    int m_tooltip_count = 0;

    explicit TestList(wxWindow* parent_win) :
        wxListCtrl(parent_win, wxID_ANY, wxDefaultPosition, wxDefaultSize,
            wxLC_REPORT | wxLC_VIRTUAL | wxLC_HRULES | wxLC_VRULES | wxLC_SINGLE_SEL)
    {
        InsertColumn(0, "Icon");
        InsertColumn(1, "Category");
        SetItemCount(50);
    }

protected:
    wxString OnGetItemText(long item, long column) const override
    {
        return wxString::Format("%ld/%ld", item, column);
    }

    void DoSetToolTip(wxToolTip* tip) override
    {
        ++m_tooltip_count;
        wxListCtrl::DoSetToolTip(tip);
    }
};

static void testTooltipText(TestList* list)
{
    CHECK(mmUpdateToolTip(list, "first"));
    CHECK(list->GetToolTipText() == "first");
    CHECK(mmUpdateToolTip(list, "second"));
    CHECK(list->GetToolTipText() == "second");
    CHECK(mmUpdateToolTip(list, ""));
    CHECK(list->GetToolTipText().empty());
}

static void testUnchangedTooltip(TestList* list, const wxString& tip)
{
    mmUpdateToolTip(list, tip);
    list->Update();
    list->m_tooltip_count = 0;

    int repaint_count = 0;
    for (int i = 0; i < 100; ++i) {
        CHECK(!mmUpdateToolTip(list, tip));
#ifdef __WXMSW__
        if (::GetUpdateRect(static_cast<HWND>(list->GetHWND()), nullptr, FALSE))
            ++repaint_count;
        list->Update();
#endif
    }
    CHECK(list->m_tooltip_count == 0);
    CHECK(repaint_count == 0);
    CHECK(list->GetToolTipText() == tip);
}

#ifdef __WXMSW__
// Verify that the repaint check above is able to detect the problem
static void testRepaintIsDetected(TestList* list)
{
    list->UnsetToolTip();
    list->Update();
    CHECK(!::GetUpdateRect(static_cast<HWND>(list->GetHWND()), nullptr, FALSE));
    list->UnsetToolTip();
    CHECK(::GetUpdateRect(static_cast<HWND>(list->GetHWND()), nullptr, FALSE));
    list->Update();
}
#endif

class TestApp : public wxApp
{
public:
    bool OnInit() override { return true; }

    int OnRun() override
    {
        wxFrame* frame = new wxFrame(nullptr, wxID_ANY, "MMEX tests");
        TestList* list = new TestList(frame);
        frame->ShowWithoutActivating();
        wxYield();

        testTooltipText(list);
        testUnchangedTooltip(list, "");
        testUnchangedTooltip(list, "tooltip");
#ifdef __WXMSW__
        testRepaintIsDetected(list);
#endif

        frame->Destroy();
        if (s_failed == 0)
            std::puts("all checks passed");
        return s_failed == 0 ? 0 : 1;
    }
};

wxIMPLEMENT_APP_CONSOLE(TestApp);
