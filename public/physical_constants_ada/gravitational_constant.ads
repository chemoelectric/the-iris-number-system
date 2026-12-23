pragma ada_2022;

-- gravitational_constant.ads
--
-- newton's gravitational coupling constant g in m^3 / (kg * s^2)
-- for classical wave refraction in the electromagnetic field.
--
-- physical & metrological reality:
--   in the unified field theory, gravitation is classical wave
--   refraction with field susceptibility:
--     kappa = (8.0 * pi * g) / (c^4)
--   and dimensionless proton coupling:
--     alpha_g = (g * m_p^2) / (hbar * c)
--
--   unlike the fine-structure constant alpha or proton-to-electron
--   mass ratio m_p / m_e, g in conventional si units is directly
--   measured by torsion-balance and interferometric calipers
--   (codata nominal 6.674_30e-11, relative uncertainty ~ 2.2e-5).
--
--   derived scales such as the planck mass
--     m_planck = sqrt ((hbar * c) / g)
--   inherit half the relative uncertainty of g (~ 1.1e-5).

generic
   type real_type is digits <>;
   with function get_c return real_type;
   with function compute_hbar
     (relative_tolerance : in real_type) return real_type;
   with function sqrt (x : in real_type) return real_type;
package gravitational_constant is

   -- codata 2018/2022 empirical nominal value of g (m^3 / (kg * s^2))
   empirical_g_nominal : constant real_type := 6.674_30e-11;

   -- codata 2018/2022 relative standard uncertainty of g (~ 22 ppm)
   empirical_relative_uncertainty : constant real_type := 2.2e-5;

   -- empirical precision bound for si caliper calibration
   empirical_precision_limit : constant real_type := 2.2e-5;

   type calibrated_result is record
      nominal_value        : real_type;
      absolute_uncertainty : real_type;
      relative_uncertainty : real_type;
      derived_m_planck     : real_type;
      m_planck_rel_err     : real_type;
      caliper_bounded      : boolean;
   end record;

   -- returns empirical caliper g (clamped to empirical bound).
   function compute
     (relative_tolerance : in real_type := empirical_precision_limit)
      return real_type
   with
      pre  => relative_tolerance > 0.0,
      post => compute'result > 6.674e-11
              and compute'result < 6.675e-11;

   -- full metrological report taking empirical g as primary input
   -- and deriving m_planck = sqrt ((hbar * c) / g).
   function compute_with_uncertainty
     (g_caliper : in real_type := empirical_g_nominal;
      g_rel_err : in real_type := empirical_relative_uncertainty)
      return calibrated_result
   with
      pre => g_caliper > 0.0 and g_rel_err >= 0.0;

end gravitational_constant;
