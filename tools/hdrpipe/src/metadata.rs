//! Stream HDR / Dolby Vision metadata classification from libmpv properties.

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum HdrFormat {
    Sdr = 0,
    Hdr10 = 1,
    Hdr10Plus = 2,
    Hlg = 3,
    DvP5 = 4,
    DvP7Mel = 5,
    DvP7Fel = 6,
    DvP81 = 7,
    DvOther = 8,
}

impl HdrFormat {
    pub fn is_dv(self) -> bool {
        matches!(
            self,
            Self::DvP5 | Self::DvP7Mel | Self::DvP7Fel | Self::DvP81 | Self::DvOther
        )
    }

    pub fn is_dv_p7(self) -> bool {
        matches!(self, Self::DvP7Mel | Self::DvP7Fel)
    }

    pub fn has_dynamic_metadata(self) -> bool {
        self.is_dv() || matches!(self, Self::Hdr10Plus)
    }

    pub fn is_hdr(self) -> bool {
        !matches!(self, Self::Sdr)
    }

    pub fn can_strip_dv_to_hdr10(self) -> bool {
        // CRITICAL: Profile 5 uses IPTPQc2 with NO HDR10 base layer.
        // Stripping dolbyvision=no on P5 produces corrupted green/magenta video.
        matches!(self, Self::DvP7Mel | Self::DvP7Fel | Self::DvP81 | Self::DvOther)
    }

    pub fn label(self) -> &'static str {
        match self {
            Self::Sdr => "SDR",
            Self::Hdr10 => "HDR10",
            Self::Hdr10Plus => "HDR10+",
            Self::Hlg => "HLG",
            Self::DvP5 => "DV Profile 5",
            Self::DvP7Mel => "DV Profile 7 MEL",
            Self::DvP7Fel => "DV Profile 7 FEL",
            Self::DvP81 => "DV Profile 8.1",
            Self::DvOther => "Dolby Vision",
        }
    }

    pub fn short_label(self) -> &'static str {
        match self {
            Self::Sdr => "none",
            Self::Hdr10 => "HDR10",
            Self::Hdr10Plus => "HDR10+",
            Self::Hlg => "HLG",
            Self::DvP5 => "DV P5",
            Self::DvP7Mel => "DV P7 MEL",
            Self::DvP7Fel => "DV P7 FEL",
            Self::DvP81 => "DV P8.1",
            Self::DvOther => "DolbyVision",
        }
    }
}

pub fn classify_format(
    dv_profile: i32,
    el_type: &str,
    has_dv_el_track: bool,
    has_hdr10_plus: bool,
    primaries: &str,
    gamma: &str,
    colormatrix: &str,
) -> HdrFormat {
    if dv_profile > 0 {
        return match dv_profile {
            5 => HdrFormat::DvP5,
            7 => {
                if el_type.eq_ignore_ascii_case("FEL") || (el_type.is_empty() && has_dv_el_track) {
                    HdrFormat::DvP7Fel
                } else {
                    HdrFormat::DvP7Mel
                }
            }
            8 => HdrFormat::DvP81,
            _ => HdrFormat::DvOther,
        };
    }

    // Fallback heuristic if mpv reports dolbyvision colorspace/matrix without profile int
    if colormatrix.eq_ignore_ascii_case("dolbyvision") {
        if gamma.eq_ignore_ascii_case("pq") {
            return if has_dv_el_track {
                HdrFormat::DvP7Fel
            } else {
                HdrFormat::DvP81
            };
        }
        return HdrFormat::DvP5;
    }

    if has_hdr10_plus {
        return HdrFormat::Hdr10Plus;
    }

    let is_pq = gamma.eq_ignore_ascii_case("pq") || gamma.eq_ignore_ascii_case("smpte2084");
    let is_hlg = gamma.eq_ignore_ascii_case("hlg") || gamma.eq_ignore_ascii_case("arib-std-b67");
    let is_2020 = primaries.eq_ignore_ascii_case("bt.2020") || primaries.eq_ignore_ascii_case("bt2020");

    if is_pq {
        return HdrFormat::Hdr10;
    }
    if is_hlg {
        return HdrFormat::Hlg;
    }
    if is_2020 && (gamma.is_empty() || gamma.eq_ignore_ascii_case("auto")) {
        return HdrFormat::Hdr10;
    }
    HdrFormat::Sdr
}

pub fn is_dv_init_error(log_line: &str) -> bool {
    let l = log_line.to_ascii_lowercase();
    let mentions_dv = l.contains("dovi")
        || l.contains("dolby")
        || l.contains("enhancement layer")
        || l.contains("el layer")
        || l.contains("nlq")
        || l.contains("rpu");
    let mentions_err = l.contains("fail")
        || l.contains("error")
        || l.contains("unsupported")
        || l.contains("invalid")
        || l.contains("discard")
        || l.contains("could not");
    mentions_dv && mentions_err
}
