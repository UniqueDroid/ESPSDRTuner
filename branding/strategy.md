# Strategy

This is based on the README, the plan and the firmware in this repo. No user interviews were held, so the audience and the assumptions are guesses that still have to prove themselves.

## Who it is for

People who tinker with ESP32 boards and often already own a T-Display S3 or a CYD. They know how to flash a board but usually have no radio test equipment.

## The job

"When my Wi-Fi or Bluetooth acts up, or I am simply curious, I want to see what is happening on 2.4 GHz without buying a measuring device."

## What they would use instead

| Alternative | What is missing |
| --- | --- |
| Wi-Fi analyser app | Shows networks but no raw spectrum. Bluetooth and microwave ovens stay invisible. |
| Scanner with an nRF24 module | Needs an extra module and wiring. |
| Typical RTL-SDR stick | Does not reach 2.4 GHz and needs a computer. |
| Spectrum analyser | Measures more accurately but is a separate device. |

This comparison rests on general knowledge, not on market research.

## The promise

The radio is already in your ESP32. The structure of the page follows from that:

1. **Show, don't explain:** The tuner is on the first screen and can be dragged.
2. **Understand:** This is what Wi-Fi, Bluetooth and a microwave oven look like.
3. **Does my board fit?** Two boards, one file each.
4. **Get going:** Four steps to your own first waterfall.
5. **Stay honest:** Where the project stands and what it can't receive.

## Risky assumptions

| Assumption | How we will notice |
| --- | --- |
| The phone stays connected during capture. | Result of the Wi-Fi test. If it fails, the page has to be rethought. |
| "Tuner" is not mistaken for a radio. | Questions about FM in the issues. |
| People get through the instructions. | Test results posted in issues. The GitHub login for the download is the biggest hurdle. |

## Success

The number that matters most is how many people see a waterfall of their own. It can be measured through reported test results, because the site collects no data.

A sensible next step is to offer the firmware as a GitHub release. That removes the login before the download.
