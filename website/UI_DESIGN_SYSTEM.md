<!-- Adapted for JAIRU Smart Power Meter | Format: v2 -->
<!-- Structure, geometry (18px cards, 50px pill CTAs), spacing, and motion preserved from the original UI Design System. Colors, fonts, icons, and tokens mapped to JAIRU's dark IoT palette. -->

# JAIRU Design System Specification

## 0. Brand Context

**JAIRU Smart Power Meter** is a real-time IoT power monitoring, TinyML energy forecasting, prepaid quota management, and automated WhatsApp alert platform built for residential electrical transparency and MCB safety.

The product persona is structured across four observable qualities:
- **Operational Clarity** (high-contrast `#E0E0E0` numeric readouts with `tabular-nums` and disciplined weight hierarchy keep live telemetry effortless to scan)
- **Electrical Precision** (distinct semantic accents separate power quantities: electric blue `#3B82F6` for active power, amber `#F59E0B` for apparent power/runway, emerald `#10B981` for voltage/quota/healthy state)
- **Grounded Modernity** (`Inter` sans-serif paired with generous `18px` rounded cards and `50px` pill CTAs softens dense technical metrics)
- **Low-Noise Dark Canvas** (layered charcoal surfaces `#121212` → `#181818` → `#1E1E1E` with subtle `#2E2E2E` hairline borders prevent eye fatigue during continuous monitoring)

## 1. Visual Theme & Atmosphere

The interface balances real-time telemetry gravity with calm, approachable usability. Instead of heavy drop shadows or glowing neon, visual hierarchy relies on crisp tonal stepping across dark neutral surfaces and clean `1px` `#2E2E2E` borders.

Typography is anchored by `Inter` with `font-variant-numeric: tabular-nums` on every live readout so rapidly updating Watt, VA, Volt, Ampere, and kWh values never jitter horizontally. Action controls use the signature `50px` pill geometry, while primary metric panels, charts, and modal containers use `18px` rounded corners.

**Design Principles:**
- **Semantic Color Coding**: Blue `#3B82F6` is reserved for primary actions and active power (W). Amber `#F59E0B` marks apparent power (VA), runway warnings, and MCB load caution. Emerald `#10B981` marks safe/online states, voltage, and quota top-up actions. Rose `#F43F5E` / `#EF4444` marks critical overload, cut-off, and destructive resets.
- **Rhythmic Modular Spacing**: Layout adheres to a `4px` base increment, with `16px`–`24px` card padding and clean grid gutters.
- **Contained Card Architecture**: Metric readouts, ECharts panels, relay controls, AI advisory, and WAHA panels live inside `18px` rounded enclosures.
- **Elevation through Separation**: Layering relies on crisp `#2E2E2E` hairlines and tonal surface shifts (`#121212` → `#181818` → `#1E1E1E`) rather than diffusive drop shadows.

**Key Characteristics:**
- Primary brand accent — electric blue `#3B82F6`
- Baseline typography — clean sans-serif `Inter` with `tabular-nums`
- Primary text standard — `#E0E0E0` on `#121212` / `#1E1E1E`
- Heavyweight telemetry readouts — weight `700`–`800` for instant glanceability
- Action element geometry — pill buttons with `50px` border radius
- Structural card rounding — consistent `18px` border radius on cards and panels
- Border framing — neutral `#2E2E2E` `1px` dividers
- Minimalist shadow footprint — flat surfaces; subtle shadow reserved for modals & tooltips
- Secondary energy tokens — amber `#F59E0B`, emerald `#10B981`, purple `#A855F7`, sky `#38BDF8`

## 2. Color Palette & Roles

### Brand & Semantic Accents

| Role | Token / Tailwind | Hex | Usage Context |
|---|---|---|---|
| Primary Blue | `primary` | `#3B82F6` | Primary CTA buttons, active nav state, Daya Aktif (W), AI action |
| Primary Hover | `primary-hover` | `#2563EB` | Hover & pressed states on primary CTAs |
| Primary Soft | `primary-container` | `rgba(59, 130, 246, 0.15)` | Active sidebar pill fill, subtle blue badges |
| Amber (Apparent / Warning) | `secondary` | `#F59E0B` | Daya Semu (VA), runway timers, warning states, chart dashed line |
| Emerald (Healthy / Voltage / Quota) | `success` | `#10B981` | Online ESP32/WAHA status, voltage (V), top-up CTA, relay ON |
| Purple (Current) | `current` | `#A855F7` | Kuat Arus (A) readout & chart series |
| Sky (Power Factor) | `pf` | `#38BDF8` | Faktor Daya (Cos φ) readout & info badges |
| Rose / Red (Danger) | `error` | `#EF4444` / `#F43F5E` | Overload ≥85%, MCB limit line, relay OFF, reset/logout destructive actions |
| Indigo (Dawn Risk) | `dawn` | `#6366F1` | Dawn risk alert rule badge & toggle |

### Structural Neutrals & Surfaces

| Role | Token / Tailwind | Hex | Usage Context |
|---|---|---|---|
| Base Canvas | `background` | `#121212` | Main app background, input fills, recessed tracks |
| Elevated Chrome | `surface-elevated` | `#181818` | Desktop sidebar, sticky top bar, mobile bottom nav, footer, nested panels |
| Card Surface | `surface` | `#1E1E1E` | Primary cards, charts, modals, tables |
| Hover Surface | `surface-hover` | `#262626` | Interactive row hover, secondary buttons |
| Hairline Border | `outline-variant` | `#2E2E2E` | Card borders, dividers, table lines, chart grid |
| Active Border | `outline` | `#3E3E3E` | Focused/hovered card borders, inactive toggles |
| Primary Text | `on-surface` | `#E0E0E0` | Headings, metric values, primary copy |
| Supporting Text | `on-surface-variant` | `#D4D4D4` | Body descriptions, AI recommendations |
| Muted Text | `muted` | `#9E9E9E` | Labels, metadata, axis ticks, inactive nav items |
| Quota Card Gradient | `quota-gradient` | `#1E1E1E → #2D3A0F → #465A11` | Highlight background for Sisa Kuota Listrik card |

### CSS Variables

```css
:root {
  --color-primary: #3B82F6;
  --color-primary-hover: #2563EB;
  --color-secondary: #F59E0B;
  --color-success: #10B981;
  --color-error: #EF4444;
  --color-background: #121212;
  --color-surface: #1E1E1E;
  --color-surface-elevated: #181818;
  --color-surface-hover: #262626;
  --color-border: #2E2E2E;
  --color-text: #E0E0E0;
  --color-text-secondary: #D4D4D4;
  --color-text-muted: #9E9E9E;
}
```

## 3. Typography Rules

Typography is powered by `Inter` across all UI, navigation, buttons, and numeric telemetry (`tabular-nums`).

### Type Hierarchy Table

| Role | Font Family | Size | Weight | Line Height | Notes |
|---|---|---|---|---|---|
| Primary Metric Readout | `Inter` | 36px–48px | 800 | 1.1 | `tabular-nums` (W, VA, kWh, Jam) |
| Secondary Metric Readout | `Inter` | 24px–36px | 800 | 1.15 | `tabular-nums` (V, A, PF%, History KPIs) |
| Page Title / Panel H2 | `Inter` | 16px–20px | 700 | 1.25 | Card & view headers |
| Card Title / Subheader | `Inter` | 14px | 700 | 1.35 | Section titles, chart headers |
| Body Regular | `Inter` | 14px | 400 | 1.5 | AI advisory copy, descriptions |
| Button Action | `Inter` | 12px–14px | 600 | 1.0 | Pill CTAs (`50px` radius) |
| Table / Compact Copy | `Inter` | 12px | 400–600 | 1.4 | Telemetry & audit log tables |
| Overline / Label | `Inter` | 11px–12px | 500 | 1.3 | Metric labels, timestamps, badges |
| Micro Tag | `Inter` | 10px | 600 | 1.2 | Category badges, MQTT topic tags |

### Typography Strategies

- **Numeric Discipline**: Always apply `.tabular-nums` to real-time numbers, timestamps, costs, and table columns.
- **Weight Pairings**: Headings and metrics use `700`–`800`. Actions use `600`. Descriptions use `400`.
- **Proportional Leading**: Big metrics stay tight (`1.1`); readable descriptions stay comfortable (`1.5`).

## 4. Component Stylings

### Buttons

#### Primary Pill Button (CTA)
- Background: `#3B82F6` (`primary`)
- Text Color: `#FFFFFF`
- Typography: `Inter`, 12px–14px, weight `600`
- Border Radius: `50px` (pill shape)
- Padding: `10px 20px` (mobile primary actions `min-height: 40px–44px`)
- Hover: `#2563EB`
- Active: `scale(0.98)`
- Transition: `0.2s–0.3s ease`

#### Secondary / Ghost Pill Button
- Background: `#262626`
- Border: `1px solid #2E2E2E`
- Text Color: `#E0E0E0`
- Border Radius: `50px`
- Hover: background `#333333`, border-color `#3E3E3E`

#### Semantic Action Buttons
- Positive / Top-Up / Relay ON: `#059669` / `#10B981`
- Destructive / Reset / Relay OFF: `#BE123C` / `#E11D48` or soft `bg-rose-500/10 border-rose-500/30 text-rose-400`

### Cards & Containers

#### Telemetry / Feature Card
- Background: `#1E1E1E`
- Border: `1px solid #2E2E2E`
- Border Radius: `18px`
- Padding: `16px` (mobile) to `20px` (desktop)
- Overflow: `hidden` (prevents charts/tables from causing horizontal overflow)
- Hover (interactive cards): border-color `#3E3E3E`

#### Quota Highlight Card (Sisa Kuota Listrik)
- Background: linear-gradient `#1E1E1E` → `#2D3A0F` → `#465A11`
- Border: `1px solid #2E2E2E`
- Border Radius: `18px`
- Action button: pill CTA **Kelola Saldo** opens `SaldoModal`

### Navigation & Chrome

- **Desktop Sidebar (`>= 768px`)**: Fixed left `256px` (`w-64`), background `#181818`, right border `1px solid #2E2E2E`, active nav uses pill fill `bg-[#3B82F6]/15 border-[#3B82F6]/30`.
- **Sticky Top Bar**: Background `#181818/95` with `backdrop-blur`, bottom border `1px solid #2E2E2E`, houses page breadcrumb and real-time **Beban MCB** progress bar.
- **Mobile Bottom Navigation (`< 768px`)**: Fixed bottom bar, background `#181818/95` with `backdrop-blur`, 3 equal tabs (`Dasbor`, `Riwayat`, `WhatsApp`), respects `safe-area-inset-bottom`.

## 5. Layout Principles

4px modular spacing grid with comfortable breathing room on desktop and tight, overflow-free stacking on mobile.

### Spacing Scale

| Token | Dimension | Common Use Case |
|---|---|---|
| `space-1` | 4px | Fine alignment, icon-to-text micro gap |
| `space-2` | 8px | Badge padding, inline button gaps |
| `space-3` | 12px | Compact mobile card padding, form rows |
| `space-4` | 16px | Grid gutters, standard card padding |
| `space-5` | 20px | Desktop card padding, section vertical gaps |
| `space-6` | 24px | Modal padding, container lateral margins |

### Grid & Container
- Max Content Width: `1280px` (`max-w-7xl`, centered)
- Main Padding: `12px–16px` mobile, `24px` desktop
- Never allow horizontal page overflow (`min-w-0` + `overflow-x-hidden` on main shell)

## 6. Depth & Elevation

Flat, border-separated dark architecture:
- **Flat / None** (`none`): Cards, panels, tables, chart containers.
- **Modal / Tooltip Elevation**: `0 4px 16px rgba(0, 0, 0, 0.45)` with `backdrop-blur-sm` scrim (`bg-black/75`) on dialogs and ECharts tooltips.

## 6.5. Motion System

| Tier | Duration | Easing | Usage Context |
|---|---|---|---|
| Fast Feedback | `200ms–300ms` | `ease` | Button color shifts, toggle switch thumb, hover borders |
| State Transition | `300ms–500ms` | `ease-in-out` | Modal fade/enter, load bar width transitions |

Respect `prefers-reduced-motion: reduce` by collapsing animations and transitions.

## 7. Content & Voice

- **Language**: Indonesian (`id`) with standard electrical units (`W`, `VA`, `V`, `A`, `kWh`, `%`, `Jam`).
- **Tone**: Concise, technical, actionable, and trustworthy.
- **No decorative clutter**: Keep labels short and unambiguous so dashboards stay scannable on mobile.

## 8. Do's and Don'ts

### Do's
- DO use `#121212` for base canvas, `#181818` for chrome/sidebar, and `#1E1E1E` for card surfaces.
- DO use `#2E2E2E` `1px` borders for clean separation instead of heavy shadows.
- DO use `18px` rounded corners on cards/modals and `50px` pill radius on primary buttons.
- DO apply `tabular-nums` on every numeric telemetry value, timestamp, and table column.
- DO keep interactive charts on **Apache ECharts (`vue-echarts`)** with dark tooltips and subtle linear gradients.

### Don'ts
- DON'T switch back to harsh pure black `#000000` for card surfaces.
- DON'T introduce arbitrary colors outside the semantic palette (`#3B82F6`, `#F59E0B`, `#10B981`, `#A855F7`, `#38BDF8`, `#EF4444`/`#F43F5E`).
- DON'T stack heavy drop shadows on dashboard cards.
- DON'T let charts or wide tables break mobile layout width.

## 9. Accessibility Contract

- **Target Compliance**: WCAG 2.1 AA
- **Primary Text Contrast**: `#E0E0E0` on `#1E1E1E` (~11.9:1) and `#121212` (~14.1:1).
- **Muted Text Contrast**: `#9E9E9E` on `#1E1E1E` (~5.6:1).
- **Primary Action Contrast**: `#FFFFFF` on `#3B82F6` / `#2563EB` (legible across states).
- **Touch Targets**: Mobile buttons and nav tabs sized comfortably for thumb interaction (`>= 40px–44px`).
- **Keyboard & ARIA**: Modals support `Esc` close, `role="dialog"`, `aria-modal="true"`; toggles expose `aria-pressed` / proper labels.

## 10. Responsive Behavior

| Device Category | Breakpoint | Layout Adaptation |
|---|---|---|
| Mobile | `< 640px` | Single-column stack (2-col compact KPIs on History), bottom navigation bar, full-width pill action buttons, scrollable tables |
| Tablet | `640px–1023px` | 2-column metric grids, desktop sidebar visible from `768px` (`md:`) |
| Desktop | `>= 1024px` | 3-column chart split (`2:1` live vs forecast), 4-column History KPIs, centered `max-w-7xl` container |

## 11. State Matrix

| Component | Default | Hover | Active / Pressed | Disabled |
|---|---|---|---|---|
| Primary Pill Button | bg `#3B82F6`, text `#FFFFFF`, radius `50px` | bg `#2563EB` | `scale(0.98)` | opacity `0.5`, cursor `not-allowed` |
| Secondary Pill Button | bg `#262626`, border `#2E2E2E`, text `#E0E0E0` | bg `#333333`, border `#3E3E3E` | `scale(0.98)` | opacity `0.5` |
| Telemetry Card | bg `#1E1E1E`, border `#2E2E2E`, radius `18px` | border `#3E3E3E` (if interactive) | — | opacity `0.6` |
| Sidebar Nav Item | text `#9E9E9E` | bg `#262626`, text `#E0E0E0` | bg `#3B82F6/15`, border `#3B82F6/30`, text `#E0E0E0` | — |

## 12. Iconography & Data Visualization

- **Icons**: `lucide-vue-next` (stroke `1.75–2`, sizes `14px`–`24px`).
- **Charts**: **Apache ECharts (`echarts` + `vue-echarts`)** with `autoresize`, vertical linear gradients, crosshair `tooltip.trigger: 'axis'`, and `markLine` for MCB contract limits.

## 13. Agent Prompt Guide

```markdown
Implement JAIRU Smart Power Meter UI components following these exact design tokens:
- Font Family: "Inter", -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif (use tabular-nums on all numeric readouts)
- Dark Palette:
  * Base Canvas: #121212
  * Elevated Chrome (sidebar/topbar/footer/nested): #181818
  * Card Surface: #1E1E1E (hover: #262626)
  * Hairline Border: 1px solid #2E2E2E (hover/active: #3E3E3E)
  * Primary Text: #E0E0E0 | Secondary: #D4D4D4 | Muted: #9E9E9E
  * Primary Action / Active Power: #3B82F6 (hover: #2563EB)
  * Apparent Power / Warning / Runway: #F59E0B
  * Healthy / Voltage / Quota / Top-Up: #10B981
  * Current: #A855F7 | Power Factor: #38BDF8 | Danger: #EF4444 / #F43F5E
- Geometry:
  * Cards & Modals: border-radius 18px, border 1px solid #2E2E2E
  * Primary & Secondary Buttons: border-radius 50px (pill shape)
  * Elevation: flat, hairline-separated (subtle shadow only for modals/tooltips)
- Spacing: 4px base increment; card padding 16px (mobile) to 20px (desktop), grid gap 16px
- Icons: lucide-vue-next | Charts: Apache ECharts (vue-echarts)
```
