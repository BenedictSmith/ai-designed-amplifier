# Development plan: public extract

The goal is a one-off enclosed, programmed five-channel amplifier for five passive speakers and a separately powered subwoofer. Rev B remains on fabrication hold. Rev D is the current unbuilt proposal. The owner's listening goal is coverage at the kitchen worktop, in the hall and at the lounge seat; there is no request for hours of full-power sine output.

## Installed speakers and routing

The set was identified on 2 December 2026 as a Canton Movie 130 or 135, probably 135, from the speaker labels and dimensions. Earlier references to Movie 260 were mistaken. Five separate two-wire runs feed four satellites and a centre speaker; the powered Class II sub uses a mono RCA input. Start with a 120 Hz high-pass for the passive speakers and a low-pass to the sub, then adjust by listening at the three positions. [Canton Plus MX.3 specifications](https://www.canton.de/pdf/product/7c264e19122845349e6a9830b328707e) rate the satellites 4–8 Ω nominal; a minimum impedance is not published.

At home, one satellite driven full range by a separate amplifier reached about **5.4 Vrms** at the loudest wanted music level. This informal reading did not use the proposed 120 Hz high-pass or the final amplifier. Home impedance readings across the speaker set were about **4.6–7.5 Ω**. Their setup and frequency range have not been independently documented here; [BR-P2](../hardware/rev-d/BENCH-REQUIREMENTS.md) still calls for a controlled sweep of each installed speaker and cable.

The owner chose to retain **5 × 20 W music-peak headroom**. The intended qualification is a 10-second full-power sine check after warm-up plus a music-like noise run to thermal equilibrium, with separate DC-path heating checks. See [the current bench gates](../hardware/rev-d/BENCH-REQUIREMENTS.md) and [the recorded decisions](../hardware/rev-d/DECISIONS.md). No Rev D board has been built or measured.
