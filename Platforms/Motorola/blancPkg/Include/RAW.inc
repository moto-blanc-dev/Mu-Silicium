  FILE FREEFORM = A1E235DE-E825-4591-9623-C43175811826 {
    SECTION UI = "SecParti.cfg"
    SECTION RAW = Binaries/blanc/RawFiles/SecParti.cfg
  }

  FILE FREEFORM = 21E9BDD9-6C3F-4F10-84A5-BBEC322741F1 {
    SECTION UI = "uefipil.cfg"
    SECTION RAW = Binaries/blanc/RawFiles/uefipil.cfg
  }

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  FILE FREEFORM = DE2AEBAE-D21A-44A1-B7BF-60BF80AF4932 {
    SECTION UI = "Panel_mot_csot_nt37900_809_2484x2232_dsc_cmd.xml"
    SECTION RAW = Binaries/blanc/RawFiles/Panel_mot_csot_nt37900_809_2484x2232_dsc_cmd.xml
  }

  FILE FREEFORM = 92A633E2-D590-4D69-8B24-F97BBD45C7DB {
    SECTION UI = "Panel_mot_csot_nt37900_809_2484x2232_dsc_cmd_v1.xml"
    SECTION RAW = Binaries/blanc/RawFiles/Panel_mot_csot_nt37900_809_2484x2232_dsc_cmd_v1.xml
  }

  FILE FREEFORM = F799BF34-BB87-410C-8C6E-9D8E3A77DD19 {
    SECTION UI = "Panel_mot_csot_nt37707_667_1080x2520_dsc_cmd.xml"
    SECTION RAW = Binaries/blanc/RawFiles/Panel_mot_csot_nt37707_667_1080x2520_dsc_cmd.xml
  }

  FILE FREEFORM = 6AF13CFB-BEDF-4C97-A652-399247BB41F9 {
    SECTION UI = "Panel_mot_csot_nt37707_667_1080x2520_dsc_cmd_v1.xml"
    SECTION RAW = Binaries/blanc/RawFiles/Panel_mot_csot_nt37707_667_1080x2520_dsc_cmd_v1.xml
  }

  FILE FREEFORM = 57B0F659-D3C4-4B38-BF9B-F29E873C60C5 {
    SECTION UI = "Panel_mot_csot_nt37707_667_1080x2520_dsc_cmd_v2.xml"
    SECTION RAW = Binaries/blanc/RawFiles/Panel_mot_csot_nt37707_667_1080x2520_dsc_cmd_v2.xml
  }

  FILE FREEFORM = 7CDEB12E-6D1F-4F7B-B64B-6A65A8CEF0E9 {
    SECTION UI = "Panel_mot_csot_nt37707_667_1080x2520_dsc_cmd_v3.xml"
    SECTION RAW = Binaries/blanc/RawFiles/Panel_mot_csot_nt37707_667_1080x2520_dsc_cmd_v3.xml
  }

  FILE FREEFORM = 65B07646-DE8D-4159-975C-2CB7956F825A {
    SECTION UI = "Panel_mot_dummy.xml"
    SECTION RAW = Binaries/blanc/RawFiles/Panel_mot_dummy.xml
  }

  FILE FREEFORM = 772F7410-1734-4AA5-86E7-D03F3FAA92B5 {
    SECTION UI = "Panel_mot_dummy_dsi1.xml"
    SECTION RAW = Binaries/blanc/RawFiles/Panel_mot_dummy_dsi1.xml
  }
!endif
