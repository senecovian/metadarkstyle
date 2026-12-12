{ Native Windows message boxes and task dialogs.
  Adapted from LazDarkDialogs and LazDarkDialogPaint, https://github.com/senecovian/LazDark
  Copyright (c) 2026 Senecovian <senecovian@gmail.com>
  LGPL 2.1 or later with the linking exception in uWin32WidgetSetDark.pas. }

const
  VSCLASS_DARK_TASKDIALOG = 'DarkMode_Explorer::TaskDialog';

function HasDarkTaskTheme: Boolean;
var
  Theme: HTHEME;
  Back, Text: COLORREF;
begin
  Result:= False;
  if not (Assigned(SetWindowSubclass) and Assigned(RemoveWindowSubclass) and
    Assigned(DefSubclassProc) and Assigned(TrampolineOpenThemeData) and Assigned(CloseThemeData) and
    Assigned(GetThemeColor) and Assigned(GetThemeTextExtent) and Assigned(TrampolineDrawThemeText)) then Exit;
  Theme:= TrampolineOpenThemeData(0, VSCLASS_DARK_TASKDIALOG);
  if Theme = 0 then Exit;
  try
    if (GetThemeColor(Theme, TDLG_PRIMARYPANEL, 0, TMT_FILLCOLOR, Back) <> S_OK) or
      (GetThemeColor(Theme, TDLG_CONTENTPANE, 0, TMT_TEXTCOLOR, Text) <> S_OK) or
      (GetRValue(Back) >= 128) or (GetGValue(Back) >= 128) or (GetBValue(Back) >= 128) or
      (GetRValue(Text) < 160) or (GetGValue(Text) < 160) or (GetBValue(Text) < 160) then Exit;
  finally
    CloseThemeData(Theme);
  end;
  Result:= True;
end;

{ FPC 3.2.2 has no OleAcc unit. These are the standard IAccessible methods
  through accLocation, in COM order. No providers are retained after paint. }
type
  IAccessible = interface(IDispatch)
    ['{618736E0-3C3D-11CF-810C-00AA00389B71}']
    function Parent(out Value: IDispatch): HRESULT; stdcall;
    function ChildCount(out Count: LongInt): HRESULT; stdcall;
    function Child(ID: OleVariant; out Value: IDispatch): HRESULT; stdcall;
    function Name(ID: OleVariant; out Text: WideString): HRESULT; stdcall;
    function GetValue(ID: OleVariant; out Text: WideString): HRESULT; stdcall;
    function Description(ID: OleVariant; out Text: WideString): HRESULT; stdcall;
    function Role(ID: OleVariant; out Value: OleVariant): HRESULT; stdcall;
    function State(ID: OleVariant; out Value: OleVariant): HRESULT; stdcall;
    function Help(ID: OleVariant; out Text: WideString): HRESULT; stdcall;
    function HelpTopic(out FileName: WideString; ID: OleVariant; out Topic: LongInt): HRESULT; stdcall;
    function KeyboardShortcut(ID: OleVariant; out Text: WideString): HRESULT; stdcall;
    function Focus(out Value: OleVariant): HRESULT; stdcall;
    function Selection(out Value: OleVariant): HRESULT; stdcall;
    function DefaultAction(ID: OleVariant; out Text: WideString): HRESULT; stdcall;
    function Select(Flags: LongInt; ID: OleVariant): HRESULT; stdcall;
    function Location(out X, Y, W, H: LongInt; ID: OleVariant): HRESULT; stdcall;
  end;
const
  IID_Acc: TGUID = '{618736E0-3C3D-11CF-810C-00AA00389B71}';
function AccessibleObjectFromWindow(Wnd: HWND; ID: DWORD; constref IID: TGUID;
  out Obj: IAccessible): HRESULT; stdcall; external 'oleacc.dll';
function AccessibleChildren(const Obj: IAccessible; Start, Count: Integer;
  Items: POleVariant; out Read: Integer): HRESULT; stdcall; external 'oleacc.dll';

type
  TTaskLabel = record
    Text: WideString;
    Bounds: TRect;
    Part, Panel: Integer;
  end;
  TTaskLabels = array of TTaskLabel;

function ReadTaskLabels(Wnd: HWND; out Labels: TTaskLabels): Boolean;
const
  OBJID_CLIENT = DWORD(-4);
  ROLE_SYSTEM_WINDOW = 9;
  ROLE_SYSTEM_STATICTEXT = 41;
  ROLE_SYSTEM_PUSHBUTTON = 43;
  ROLE_SYSTEM_CHECKBUTTON = 44;
  ROLE_SYSTEM_RADIOBUTTON = 45;
var
  Root, Child: IAccessible;
  Items: array of OleVariant;
  Count, Read, I, N, X, Y, Width, Height, Role: Integer;
  ID, Kind: OleVariant;
  Footer: Boolean;
  Link: HWND;
begin
  Result:= False;
  Labels:= nil;
  if (AccessibleObjectFromWindow(Wnd, OBJID_CLIENT, IID_Acc, Root) <> S_OK) or
    (Root = nil) or (Root.ChildCount(Count) <> S_OK) or (Count <= 0) then Exit;
  SetLength(Items, Count);
  if AccessibleChildren(Root, 0, Count, @Items[0], Read) < 0 then Exit;
  SetLength(Labels, Read);
  N:= 0;
  Footer:= False;
  for I:= 0 to Read - 1 do
  begin
    case VarType(Items[I]) of
      varDispatch:
        begin
          if not Supports(IDispatch(Items[I]), IAccessible, Child) then Continue;
          ID:= 0;
        end;
      varInteger:
        begin
          Child:= Root;
          ID:= Items[I];
        end;
      else Continue;
    end;
    if (Child.Role(ID, Kind) <> S_OK) or (VarType(Kind) <> varInteger) then Continue;
    Role:= Kind;
    if Role in [ROLE_SYSTEM_WINDOW, ROLE_SYSTEM_PUSHBUTTON] then Footer:= True;
    if not (Role in [ROLE_SYSTEM_STATICTEXT, ROLE_SYSTEM_PUSHBUTTON, ROLE_SYSTEM_CHECKBUTTON,
      ROLE_SYSTEM_RADIOBUTTON]) then Continue;
    if (Child.Location(X, Y, Width, Height, ID) <> S_OK) or
      (Width <= 0) or (Height <= 0) then Continue;
    if (Child.Name(ID, Labels[N].Text) <> S_OK) or (Labels[N].Text = '') then Continue;
    Labels[N].Bounds:= Types.Rect(X, Y, X + Width, Y + Height);
    MapWindowPoints(0, Wnd, Labels[N].Bounds, 2);
    Labels[N].Panel:= TDLG_PRIMARYPANEL;
    Labels[N].Part:= TDLG_CONTENTPANE;
    if Role in [ROLE_SYSTEM_CHECKBUTTON, ROLE_SYSTEM_RADIOBUTTON] then
    begin
      if Role = ROLE_SYSTEM_CHECKBUTTON then Labels[N].Panel:= TDLG_SECONDARYPANEL;
      Labels[N].Part:= TDLG_VERIFICATIONTEXT;
    end
    else if Role = ROLE_SYSTEM_PUSHBUTTON then
    begin
      Labels[N].Part:= TDLG_EXPANDOTEXT;
      Labels[N].Panel:= TDLG_SECONDARYPANEL;
    end
    else if Footer then
    begin
      Labels[N].Part:= TDLG_FOOTNOTEPANE;
      Labels[N].Panel:= TDLG_FOOTNOTEPANE;
    end;
    Inc(N);
  end;
  SetLength(Labels, N);
  Result:= N > 0;
  { Hyperlink-only content lives in a real SysLink, with no DirectUI label. }
  if not Result then
  begin
    Link:= FindWindowExW(Wnd, 0, 'CtrlNotifySink', nil);
    while Link <> 0 do
    begin
      if (GetWindowLong(Link, GWL_STYLE) and WS_VISIBLE <> 0) and
         (FindWindowExW(Link, 0, 'SysLink', nil) <> 0) then Exit(True);
      Link:= FindWindowExW(Wnd, Link, 'CtrlNotifySink', nil);
    end;
  end;
end;

function DialogDpi(Wnd: HWND): UINT;
begin
  {$IF LCL_FULLVERSION >= 3000000}
  Result:= Win32Int.GetDpiForWindow(Wnd);
  {$ELSE}
  Result:= Screen.PixelsPerInch;
  {$ENDIF}
end;

function DialogMetric(Index: Integer; Dpi: UINT): Integer;
begin
  {$IF LCL_FULLVERSION >= 3000000}
  Result:= Win32Int.GetSystemMetricsForDpi(Index, Dpi);
  {$ELSE}
  Result:= Windows.GetSystemMetrics(Index);
  {$ENDIF}
end;

procedure DrawTaskLabels(Wnd: HWND; DC: HDC; const Labels: TTaskLabels);
var
  Theme: HTHEME;
  R, Measured: TRect;
  I, Part, Saved, Inset: Integer;
  RTL: Boolean;
  Flags, Dpi: UINT;
  Back: COLORREF;
  S: PWideChar;
begin
  Dpi:= DialogDpi(Wnd);
  {$IF LCL_FULLVERSION >= 3000000}
  Theme:= Win32Int.OpenThemeDataForDpi(0, VSCLASS_DARK_TASKDIALOG, Dpi);
  {$ELSE}
  Theme:= TrampolineOpenThemeData(0, VSCLASS_DARK_TASKDIALOG);
  {$ENDIF}
  if Theme = 0 then Exit;
  try
    Saved:= SaveDC(DC);
    if Saved = 0 then Exit;
    try
      SetBkMode(DC, TRANSPARENT);
      RTL:= (GetWindowLong(GetParent(Wnd), GWL_EXSTYLE) and WS_EX_LAYOUTRTL <> 0) or
        (GetWindowLong(Wnd, GWL_EXSTYLE) and WS_EX_RTLREADING <> 0);
      for I:= 0 to High(Labels) do
      begin
        R:= Labels[I].Bounds;
        if not RectVisible(DC, R) then Continue;
        Part:= Labels[I].Part;
        S:= PWideChar(Labels[I].Text);
        Flags:= DT_NOPREFIX or DT_WORDBREAK;
        if RTL then Flags:= Flags or DT_RTLREADING or DT_RIGHT;
        if (I = 0) and (Part = TDLG_CONTENTPANE) and
          (GetThemeTextExtent(Theme, DC, TDLG_MAININSTRUCTIONPANE, 0, S, -1,
            Flags, @R, Measured) = S_OK) and (Measured.Height = R.Height) then
          Part:= TDLG_MAININSTRUCTIONPANE;
        if Part in [TDLG_VERIFICATIONTEXT, TDLG_EXPANDOTEXT] then
        begin
          if Part = TDLG_EXPANDOTEXT then Inset:= R.Height + MulDiv(5, Dpi, 96)
          else Inset:= DialogMetric(SM_CXMENUCHECK, Dpi) +
            2 * DialogMetric(SM_CXEDGE, Dpi);
          if RTL then Dec(R.Right, Inset + DialogMetric(SM_CXEDGE, Dpi))
          else Inc(R.Left, Inset);
          Flags:= DT_SINGLELINE or DT_VCENTER or DT_HIDEPREFIX;
          if RTL then Flags:= Flags or DT_RIGHT or DT_RTLREADING;
        end;
        if GetThemeColor(Theme, Labels[I].Panel, 0, TMT_FILLCOLOR, Back) <> S_OK then
          Back:= SysColor[COLOR_BTNFACE];
        SetBkColor(DC, Back);
        ExtTextOutW(DC, 0, 0, ETO_OPAQUE, @R, nil, 0, nil);
        if TrampolineDrawThemeText(Theme, DC, Part, 0, S, -1, Flags, 0, R) <> S_OK then
        begin
          SetTextColor(DC, SysColor[COLOR_BTNTEXT]);
          DrawTextW(DC, S, -1, R, Flags);
        end;
      end;
    finally
      RestoreDC(DC, Saved);
    end;
  finally
    CloseThemeData(Theme);
  end;
end;

function TaskThemeColor(Part, Prop: Integer; Fallback: COLORREF): COLORREF;
var
  Theme: HTHEME;
begin
  Result:= Fallback;
  Theme:= TrampolineOpenThemeData(0, VSCLASS_DARK_TASKDIALOG);
  if Theme = 0 then Exit;
  try
    if GetThemeColor(Theme, Part, 0, Prop, Result) <> S_OK then Result:= Fallback;
  finally
    CloseThemeData(Theme);
  end;
end;

procedure DrawTaskButtonCaption(Wnd: HWND; DC: HDC; R: TRect; Center: Boolean);
var
  UI, Flags: UINT;
  Text: UnicodeString;
  Pad, Width, Height, X: Integer;
  Images: BUTTON_IMAGELIST;
  CaptionRect, Size: TRect;
begin
  SelectObject(DC, HFONT(SendMessage(Wnd, WM_GETFONT, 0, 0)));
  SetLength(Text, GetWindowTextLengthW(Wnd) + 1);
  SetLength(Text, GetWindowTextW(Wnd, PWideChar(Text), Length(Text)));
  UI:= SendMessage(Wnd, WM_QUERYUISTATE, 0, 0);
  if Center then Flags:= DT_CENTER or DT_VCENTER or DT_SINGLELINE
  else Flags:= DT_WORDBREAK;
  if UI and UISF_HIDEACCEL <> 0 then Flags:= Flags or DT_HIDEPREFIX;
  if IsWindowEnabled(Wnd) then SetTextColor(DC, SysColor[COLOR_BTNTEXT])
  else SetTextColor(DC, SysColor[COLOR_GRAYTEXT]);
  SetBkMode(DC, TRANSPARENT);
  CaptionRect:= R;
  { TDM_SET_BUTTON_ELEVATION_REQUIRED_STATE puts the Windows shield in the
    button image list. Query it at paint time as callbacks can change it. }
  if Center and (SendMessage(Wnd, BCM_GETIMAGELIST, 0, LPARAM(@Images)) <> 0) and
     (Images.himl <> 0) and ImageList_GetIconSize(Images.himl, Width, Height) then
  begin
    Size:= R;
    DrawTextW(DC, PWideChar(Text), Length(Text), Size, Flags or DT_CALCRECT);
    Pad:= 2 * DialogMetric(SM_CXEDGE, DialogDpi(Wnd));
    X:= R.Left + Max(Pad, (R.Width - Width - Pad - Size.Width) div 2);
    ImageList_Draw(Images.himl, 0, DC, X, R.Top + (R.Height - Height) div 2, ILD_TRANSPARENT);
    CaptionRect.Left:= X + Width + Pad;
    Flags:= Flags and not DT_CENTER;
  end;
  DrawTextW(DC, PWideChar(Text), Length(Text), CaptionRect, Flags);
  if (GetFocus = Wnd) and (UI and UISF_HIDEFOCUS = 0) then
  begin
    if Center then
    begin
      Pad:= 2 * DialogMetric(SM_CXEDGE, DialogDpi(Wnd));
      InflateRect(R, -Pad, -Pad);
    end;
    DrawFocusRect(DC, R);
  end;
end;

procedure DrawTaskButton(Wnd: HWND; DC: HDC; R: TRect);
var
  Part: TThemedButton;
  State: UINT;
  Details: TThemedElementDetails;
  Saved: Integer;
begin
  State:= SendMessage(Wnd, BM_GETSTATE, 0, 0);
  if not IsWindowEnabled(Wnd) then Part:= tbPushButtonDisabled
  else if State and BST_PUSHED <> 0 then Part:= tbPushButtonPressed
  else if State and BST_HOT <> 0 then Part:= tbPushButtonHot
  else if GetWindowLong(Wnd, GWL_STYLE) and BS_DEFPUSHBUTTON <> 0 then Part:= tbPushButtonDefaulted
  else Part:= tbPushButtonNormal;
  Saved:= SaveDC(DC);
  if Saved = 0 then Exit;
  try
    SetBkColor(DC, TaskThemeColor(TDLG_SECONDARYPANEL, TMT_FILLCOLOR, SysColor[COLOR_BTNFACE]));
    ExtTextOutW(DC, 0, 0, ETO_OPAQUE, @R, nil, 0, nil);
    Details:= ThemeServices.GetElementDetails(Part);
    ThemeServices.DrawElement(DC, Details, R);
    DrawTaskButtonCaption(Wnd, DC, R, True);
  finally
    RestoreDC(DC, Saved);
  end;
end;

{ Keep Windows' radio glyph and hit testing. The themed button ignores
  the notification DC's text color, so paint just the caption after it. }
procedure DrawRadioText(Wnd: HWND; DC: HDC; R: TRect);
var
  Saved: Integer;
  Dpi: UINT;
begin
  Dpi:= DialogDpi(Wnd);
  Saved:= SaveDC(DC);
  if Saved = 0 then Exit;
  try
    Inc(R.Left, DialogMetric(SM_CXMENUCHECK, Dpi));
    SetBkColor(DC, TaskThemeColor(TDLG_PRIMARYPANEL, TMT_FILLCOLOR, SysColor[COLOR_BTNFACE]));
    ExtTextOutW(DC, 0, 0, ETO_OPAQUE, @R, nil, 0, nil);
    Inc(R.Left, 2 * DialogMetric(SM_CXEDGE, Dpi));
    DrawTaskButtonCaption(Wnd, DC, R, False);
  finally
    RestoreDC(DC, Saved);
  end;
end;

function TaskSinkProc(Wnd: HWND; Msg: UINT; W: Windows.WPARAM; L: Windows.LPARAM;
  ID: UINT_PTR; Data: DWORD_PTR): LRESULT; stdcall;
var
  Draw: PNMCustomDraw;
begin
  if (Data <> 0) and (Msg = WM_CTLCOLORSTATIC) then
  begin
    SetTextColor(HDC(W), SysColor[COLOR_BTNTEXT]);
    SetBkMode(HDC(W), TRANSPARENT);
    Exit(LRESULT(GetStockObject(NULL_BRUSH)));
  end;
  if Msg = WM_NCDESTROY then RemoveWindowSubclass(Wnd, @uWin32WidgetSetDark.TaskSinkProc, ID);
  Result:= DefSubclassProc(Wnd, Msg, W, L);
  if (Msg <> WM_NOTIFY) or (L = 0) then Exit;
  Draw:= PNMCustomDraw(L);
  if LongInt(Draw^.hdr.code) <> NM_CUSTOMDRAW then Exit;
  { SysLink uses COLOR_HOTLIGHT, which can be a dark grey in a user scheme.
    Keep the native underline, keyboard navigation and click handling. }
  if Data <> 0 then
  begin
    case Draw^.dwDrawStage of
      CDDS_PREPAINT: Result:= Result or CDRF_NOTIFYITEMDRAW;
      CDDS_ITEMPREPAINT:
        begin
          if Draw^.dwItemSpec = High(DWORD_PTR) then
            SetTextColor(Draw^.hdc, SysColor[COLOR_BTNTEXT])
          else
            SetTextColor(Draw^.hdc, COLORREF(Data));
          Result:= Result or CDRF_NEWFONT;
        end;
    end;
    Exit;
  end;
  case Draw^.dwDrawStage of
    CDDS_PREPAINT: Result:= Result or CDRF_NOTIFYPOSTPAINT;
    CDDS_POSTPAINT: DrawRadioText(Draw^.hdr.hwndFrom, Draw^.hdc, Draw^.rc);
  end;
end;

procedure StyleTaskSink(Wnd: HWND);
var
  Button: HWND;
  LinkColor: COLORREF;
begin
  if FindWindowExW(Wnd, 0, 'SysLink', nil) <> 0 then
  begin
    LinkColor:= TaskThemeColor(TDLG_MAININSTRUCTIONPANE, TMT_TEXTCOLOR, SysColor[COLOR_BTNTEXT]);
    SetWindowSubclass(Wnd, @TaskSinkProc, ID_SUB_DIALOG, LinkColor);
  end
  else
  begin
    Button:= FindWindowExW(Wnd, 0, 'Button', nil);
    if (Button <> 0) and (GetWindowLong(Button, GWL_STYLE) and $F in
      [BS_RADIOBUTTON, BS_AUTORADIOBUTTON]) then
      SetWindowSubclass(Wnd, @TaskSinkProc, ID_SUB_DIALOG, 0);
  end;
end;

{ DirectUI draws its native icons and panels, but its labels can keep their
  light-theme ink. Re-read the accessible text and bounds after layout changes
  so expansion, updates sent by callbacks and DPI changes use the current text. }
function TaskProc(Wnd: HWND; Msg: UINT; W: Windows.WPARAM; L: Windows.LPARAM;
  ID: UINT_PTR; Data: DWORD_PTR): LRESULT; stdcall;
var
  DC: HDC;
  PS: TPaintStruct;
  R: TRect;
  OwnDC: Boolean;
  Labels: TTaskLabels;
begin
  if Msg = WM_NCDESTROY then RemoveWindowSubclass(Wnd, @uWin32WidgetSetDark.TaskProc, ID)
  else if (Msg = WM_PAINT) or ((Msg = WM_PRINTCLIENT) and (W <> 0)) then
  begin
    if (Data = 0) and not ReadTaskLabels(Wnd, Labels) then
      Exit(DefSubclassProc(Wnd, Msg, W, L));
    OwnDC:= (Msg = WM_PAINT) and (W = 0);
    if OwnDC then DC:= BeginPaint(Wnd, @PS) else DC:= HDC(W);
    try
      GetClientRect(Wnd, R);
      if Data <> 0 then
        DrawTaskButton(Wnd, DC, R)
      else
      begin
        DefSubclassProc(Wnd, WM_PRINTCLIENT, WPARAM(DC), PRF_CLIENT or PRF_ERASEBKGND);
        DrawTaskLabels(Wnd, DC, Labels);
      end;
      Exit(0);
    finally
      if OwnDC then EndPaint(Wnd, @PS);
    end;
  end;
  Result:= DefSubclassProc(Wnd, Msg, W, L);
end;

function NativeDialogProc(Wnd: HWND; Msg: UINT; W: Windows.WPARAM; L: Windows.LPARAM;
  ID: UINT_PTR; Data: DWORD_PTR): LRESULT; stdcall;
begin
  case Msg of
    WM_NCDESTROY: RemoveWindowSubclass(Wnd, @uWin32WidgetSetDark.NativeDialogProc, ID);
    WM_CTLCOLORDLG, WM_CTLCOLORSTATIC, WM_CTLCOLORBTN:
      begin
        SetBkColor(HDC(W), SysColor[COLOR_BTNFACE]);
        if IsWindowEnabled(HWND(L)) then
          SetTextColor(HDC(W), SysColor[COLOR_BTNTEXT])
        else
          SetTextColor(HDC(W), SysColor[COLOR_GRAYTEXT]);
        Exit(LRESULT(GetSysColorBrushDark(COLOR_BTNFACE)));
      end;
  end;
  Result:= DefSubclassProc(Wnd, Msg, W, L);
end;

function StyleDialogChild(Wnd: HWND; Task: Windows.LPARAM): BOOL; stdcall;
var
  Name: array[0..31] of WideChar;
begin
  Result:= True;
  if GetClassNameW(Wnd, Name, Length(Name)) = 0 then Exit;
  if (Task <> 0) and (lstrcmpiW(Name, 'CtrlNotifySink') = 0) then
    StyleTaskSink(Wnd)
  else if lstrcmpiW(Name, 'Button') = 0 then
  begin
    if GetWindowLong(Wnd, GWL_STYLE) and $F = BS_OWNERDRAW then Exit;
    EnableDarkStyle(Wnd);
    { Only ordinary push buttons need custom painting. Leave command links
      and their notes, images and accessibility behavior to comctl32. }
    if (Task <> 0) and (GetWindowLong(Wnd, GWL_STYLE) and $F in
       [BS_PUSHBUTTON, BS_DEFPUSHBUTTON]) then
      SetWindowSubclass(Wnd, @TaskProc, ID_SUB_DIALOG, 1);
  end;
end;

{ #32770 is also used by file pickers and application-defined dialogs.
  MessageBox has a static message with ID 65535 and standard push buttons. }
function IsMessageBox(Wnd: HWND): Boolean;
var
  Child: HWND;
  Name: array[0..31] of WideChar;
  HasButton: Boolean;
begin
  Result:= False;
  if GetDlgItem(Wnd, $FFFF) = 0 then Exit;
  HasButton:= False;
  Child:= GetWindow(Wnd, GW_CHILD);
  while Child <> 0 do
  begin
    if GetClassNameW(Child, Name, Length(Name)) = 0 then Exit;
    if lstrcmpiW(Name, 'Button') = 0 then
    begin
      if not (GetDlgCtrlID(Child) in [IDOK..IDHELP, IDTRYAGAIN, IDCONTINUE]) then Exit;
      HasButton:= True;
    end
    else if (lstrcmpiW(Name, 'Static') <> 0) or
            ((GetDlgCtrlID(Child) <> $FFFF) and (GetDlgCtrlID(Child) <> 20)) then Exit;
    Child:= GetWindow(Child, GW_HWNDNEXT);
  end;
  Result:= HasButton;
end;

procedure StyleNativeDialog(Wnd: HWND);
var
  Panel: HWND;
  Labels: TTaskLabels;
begin
  if (GetWindowLong(Wnd, GWL_STYLE) and WS_CHILD <> 0) or
     not Assigned(SetWindowSubclass) or not Assigned(DefSubclassProc) or
     not Assigned(RemoveWindowSubclass) then Exit;
  Panel:= FindWindowExW(Wnd, 0, 'DirectUIHWND', nil);
  if Panel <> 0 then
  begin
    if (FindWindowExW(Panel, 0, 'CtrlNotifySink', nil) = 0) or
       not HasDarkTaskTheme or not ReadTaskLabels(Panel, Labels) then Exit;
  end
  else if not IsMessageBox(Wnd) then Exit;

  if not SetWindowSubclass(Wnd, @NativeDialogProc, ID_SUB_DIALOG, 0) then Exit;
  if Panel <> 0 then
  begin
    if not SetWindowSubclass(Panel, @TaskProc, ID_SUB_DIALOG, 0) then
    begin
      RemoveWindowSubclass(Wnd, @NativeDialogProc, ID_SUB_DIALOG);
      Exit;
    end;
    EnableDarkStyle(Wnd);
    EnableDarkStyle(Panel);
  end
  else
    AllowDarkModeForWindow(Wnd, True);
  RefreshTitleBarThemeColor(Wnd);
  EnumChildWindows(Wnd, @StyleDialogChild, Windows.LPARAM(Panel));
end;
