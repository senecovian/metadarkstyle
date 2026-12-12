program DialogDemo;

{$mode objfpc}{$H+}

uses
  Interfaces, Forms, Windows, CommCtrl, SysUtils,
  uDarkStyleParams, uDarkStyleSchemes, uMetaDarkStyle;

{$R *.res}

const
  ReviewID = 101;
  TodayID = 201;
  TomorrowID = 202;

var
  Config: TTaskDialogConfig;
  Review: TTaskDialog_Button;
  Options: array[0..1] of TTaskDialog_Button;
  Button, Radio: Integer;
  Checked: BOOL;
  Summary: UnicodeString;
  Status: HRESULT;
begin
  ApplyMetaDarkStyle(DefaultDark, pamForceDark);
  Application.Initialize;

  Config:= Default(TTaskDialogConfig);
  Config.cbSize:= SizeOf(Config);
  Config.pszWindowTitle:= 'Project';
  Config.pszMainIcon:= TD_INFORMATION_ICON;
  Config.pszMainInstruction:= 'Review project';
  Config.pszContent:= 'When should the review start?';
  Config.pszExpandedInformation:= 'You can change the schedule after the review.';
  Config.pszVerificationText:= 'Remember my choice';
  Config.dwCommonButtons:= TDCBF_CANCEL_BUTTON;
  Review.nButtonID:= ReviewID;
  Review.pszButtonText:= '&Review';
  Config.cButtons:= 1;
  Config.pButtons:= @Review;
  Config.nDefaultButton:= ReviewID;
  Options[0].nButtonID:= TodayID;
  Options[0].pszButtonText:= '&Today';
  Options[1].nButtonID:= TomorrowID;
  Options[1].pszButtonText:= 'To&morrow';
  Config.cRadioButtons:= Length(Options);
  Config.pRadioButtons:= @Options[0];
  Config.nDefaultRadioButton:= TodayID;

  Status:= CommCtrl.TaskDialogIndirect(@Config, @Button, @Radio, @Checked);
  if Status <> S_OK then
    raise Exception.CreateFmt('TaskDialogIndirect failed (HRESULT %.8x)', [Status]);
  if Button = ReviewID then
  begin
    if Radio = TomorrowID then Summary:= 'Review tomorrow.'
    else Summary:= 'Review today.';
    if Checked then Summary:= Summary + #13#10'Remember my choice was selected.';
  end
  else Summary:= 'Review canceled.';

  Windows.MessageBoxW(0, PWideChar(Summary), 'Project', MB_OK or MB_ICONINFORMATION);
end.
