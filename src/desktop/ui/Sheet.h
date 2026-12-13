#pragma once
#include "Draw.h"
#include "domain/Photo.h"
#include <afxdialogex.h>
#include <functional>
#include <future>
#include <memory>

namespace trace {
Bytes exampleImage();
void drawPhoto(Draw& d, Box bounds, const PhotoPixels& photo);
void waitUntil(CWnd* owner, std::function<bool()> ready);

template <class Work> auto runJob(CWnd* owner, Work work) {
    using namespace std::chrono_literals;
    auto job = std::async(std::launch::async, std::move(work));
    if (owner && owner->IsWindowVisible() && job.wait_for(160ms) != std::future_status::ready)
        waitUntil(owner, [&] { return job.wait_for(0ms) == std::future_status::ready; });
    return job.get();
}

// 文本、下拉框、复选框均使用原生 MFC 控件，保留输入法、粘贴和 Tab 导航。
class Sheet final : public CDialogEx {
public:
    Sheet(CWnd* parent, std::wstring caption, double width, double height, std::wstring subtitle = L"");
    void label(Box b, const std::wstring& text, double size = 14, Ink color = Body, bool bold = false);
    void edit(int id, Box b, const std::wstring& text = L"", const std::wstring& cue = L"", int limit = 256,
              bool password = false, bool multiline = false, bool readOnly = false);
    void combo(int id, Box b, const std::vector<std::wstring>& options, int selected);
    void check(int id, Box b, const std::wstring& text, bool selected);
    void button(int id, Box b, const std::wstring& text, Ink bg = Mist, Ink fg = Pine);
    void footer(const std::wstring& submit, bool danger = false);
    void enable(int id, bool flag);
    std::wstring value(int id);
    void set(int id, const std::wstring& text);
    bool ticked(int id) const;
    void tick(int id, bool checked);
    int choice(int id);
    void choose(int id, int index);
    void replace(int id, const std::vector<std::wstring>& options, int selected);
    void press(int id);
    void finish(int result);
    int show();
    void capture(const std::wstring& path);
    std::wstring error;
    std::function<void()> init, accept;
    std::function<void(int)> changed;
    std::function<void(Draw&)> custom;
    std::function<void(Sheet&)> probe;

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    BOOL OnCommand(WPARAM w, LPARAM l) override;
    afx_msg void OnDrawItem(int id, LPDRAWITEMSTRUCT item);
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC*) { return TRUE; }
    afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* wnd, UINT type);
    afx_msg LRESULT OnNcHitTest(CPoint point);
    DECLARE_MESSAGE_MAP()
private:
    enum class Type { Label, Edit, Combo, Check, Button };
    struct Field {
        Type type;
        int id;
        Box box;
        std::wstring text;
        Ink bg = Mist, fg = Body;
        double font = 14;
        bool bold = false;
        int index = 0, limit = 0;
        DWORD style = 0;
        std::wstring cue;
        std::vector<std::wstring> options;
        std::unique_ptr<CWnd> control;
    };
    std::vector<Field> fields;
    std::wstring title, note;
    double w, h, scale = 1;
    bool closed = false, ready = false;
    CFont font;
    CBrush background;
    std::exception_ptr exception;
    void render(HDC dc);
    void createField(Field& f);
    void invoke(const std::function<void()>& action);
};
} // namespace trace
