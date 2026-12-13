# Supporting TzD

TzD (Yet Another D Language) is a compiler that accepts C source almost as it is and adds protection to the places that have long been sources of instability, pointers above all. It accepts the loss of performance, and fails safe. This page explains why donations are requested, what they are used for, how to donate, the thanks offered, and the terms.

- Project page: <https://tk-developer-oss.github.io/tzd/>
- Source code: <https://github.com/TK-Developer-OSS/tzd>
- Japanese: [日本語版](jp/README.md)

## Contents

- [What TzD is](#what-tzd-is)
- [Why donations are requested](#why-donations-are-requested)
- [What donations are used for](#what-donations-are-used-for)
- [What is being worked on](#what-is-being-worked-on)
- [How to donate](#how-to-donate)
- [Thanks (Special Thanks)](#thanks-special-thanks)
- [Terms](#terms)
- [Contact](#contact)

## What TzD is

Seeing the reports of vulnerabilities that keep multiplying, and the countermeasures and real damage that follow from them, I could not bring myself to do nothing. Before ideals and identity, I think of the people who are suffering because of this. Searching for the options that are realistically open to us now is neither reckless nor sacrilegious.

TzD is a compiler built by extending the C language.

- It accepts C syntax almost 100% as it is (`.c` files compile as Managed C; `.d` files compile as TzD with the extensions; both are ABI-compatible).
- Every pointer carries bounds. Out-of-bounds access, use after free, double free and reads of uninitialized memory stop the program at the first access the rules do not allow.
- Safety comes first, and is not traded for compatibility. When something cannot be stopped, the choice is to stop, not to run through another path.
- Who may write a piece of memory can be declared in source comments (`// @tzd ...`), and writes that the declaration does not allow are stopped. Other compilers see plain comments.
- It consists of a GCC 14.4 front end (cc1tzd), a C library replacement (libc2d) and a run-time, and rests on GCC and glibc.

The D language (DMD) already exists. With respect for it and for Mr. Walter Bright, and with the view that the name of a language is not anyone's property, I deliberately named this one Yet Another D Language, TzD.

TzD is currently a research prototype. Do not treat it as proven safe. Do not use it in production.

## Why donations are requested

TzD is an open-source project that I develop as an individual. It is not a product for profit. The licenses are GPL-3.0-or-later and MIT (see the License section of the [README](../../README.md)).

Reaching the current goal takes a very large amount of AI cost (AI assistance for writing, verifying and documenting code). To release a finished version as soon as possible, I ask for support through donations.

## What donations are used for

1. **AI usage fees**: the AI services used to implement the compiler, write and verify tests, and write documentation. This is most of the spending.
2. **Compute and storage**: machines and storage for building large sources (the Linux kernel, bash, OpenSSH, OpenSSL and others) with TzD and verifying them.
3. **Equipment for verification**: equipment for trying the hardware support described below.

This is a personal project, and I do not guarantee a breakdown of the amounts received to any third party, but donations are not used for anything other than the above.

## What is being worked on

There are two verification goals.

1. **Apache HTTP Server 1.3 recompiled as Managed C** (the first proof target).
2. **Can a 2026 Linux system stop recent vulnerabilities?** On an image whose Linux kernel 6.12, bash 5.3, GNU coreutils 9.11, BusyBox 1.36.1, OpenSSH 10.2p1 and OpenSSL 3.5.6 are all built with TzD, I check whether recent vulnerabilities are stopped.
   - The question is whether they can be covered by the compiler in a **general** way (bounds checks, use-after-free and double-free detection, wiping of dead memory), not by a fix specific to each one.
   - Each vulnerability is recorded as stopped, not stopped, or out of scope (outside the checks).
   - Status: the groundwork is done (the whole image builds and runs). Recent vulnerabilities have yet to be verified.

As a next step I want to bring in hardware support. The first candidate is Intel MPX (Memory Protection Extensions), now discontinued, which can be tried with `-ftzd-mpx`. First make everything fail safe, whatever the cost; then see how far it can be made fast, and widen the PoC to the level of CPU logic and IP.

Progress is public in [STATUS.md](../../STATUS.md) and the repository history.

## How to donate

Donations are accepted through Ko-fi.

- Donation page: <https://ko-fi.com/tk110835>

[![Support TzD on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/tk110835)

1. Open the Ko-fi page from the link above.
2. Choose or enter an amount (a one-time donation; any recurring support follows Ko-fi's own mechanism).
3. Optionally write your name (or handle) and a message, and complete the payment.

Payment methods, fees and processing follow the terms of Ko-fi and the payment providers it uses. Card numbers and other payment details are handled by Ko-fi's payment providers and are not passed to the operator of TzD.

## Thanks (Special Thanks)

Supporters who say so in their Ko-fi message are listed by name (or handle) in the Special Thanks section of the [README](../../README.md).

- To be listed, say so in your Ko-fi message and give the name (or handle) to show.
- Supporters who do not ask are not listed, and their names are not made public.
- To withdraw a listing or change how a name is written, use the contact below.

## Terms

- **A donation is support with nothing in return.** It does not provide goods or services. TzD is open source and freely available to everyone; whether or how much you donate does not change the software's features, license, support or the priorities of development.
- **The only thanks is a Special Thanks listing.** There are no other benefits.
- **No warranty on TzD.** It is a research prototype provided without warranty. A donation does not create a warranty or support contract.
- **No promise of a feature or date.** I aim to release a finished version as soon as possible, but the timing and content of a release are not promised.
- **Refunds.** A donation is voluntary support, and as a rule cancellation and refund after payment are not accepted. For a clear mistake such as a wrong amount or a double payment, please use the contact below; I will check and consider a response within what Ko-fi's mechanism allows.
- **Tax.** The operator is not a public-interest corporation, and a donation may not qualify for a donation deduction. If you need a receipt or tax document, please use the payment record that Ko-fi issues.
- **Personal data.** Information entered on Ko-fi, such as your name and e-mail address, is handled under Ko-fi's privacy policy. The operator uses it only for the Special Thanks listing and for replying to inquiries, and does not provide it to third parties.

## Contact

For questions about this page, donations or Special Thanks listing, open an Issue in the GitHub repository.

- GitHub: <https://github.com/TK-Developer-OSS/tzd>

---

[README](../../README.md) · [日本語版](jp/README.md)
