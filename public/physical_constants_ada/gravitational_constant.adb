pragma ada_2022;

package body gravitational_constant is

   function compute
     (relative_tolerance : in real_type := empirical_precision_limit)
      return real_type
   is
      effective_tol : real_type := relative_tolerance;
      g_nominal     : constant real_type := empirical_g_nominal;
   begin
      if effective_tol < empirical_precision_limit then
         effective_tol := empirical_precision_limit;
      end if;
      return g_nominal;
   end compute;

   function compute_with_uncertainty
     (g_caliper : in real_type := empirical_g_nominal;
      g_rel_err : in real_type := empirical_relative_uncertainty)
      return calibrated_result
   is
      c_val     : constant real_type := get_c;
      hbar_val  : constant real_type := compute_hbar (1.0e-12);
      m_sq      : constant real_type := (hbar_val * c_val) / g_caliper;
      m_planck  : constant real_type := sqrt (m_sq);
      g_abs_err : constant real_type := g_caliper * g_rel_err;
      -- since m_planck ~ g^(-1/2), delta_m / m = 0.5 * delta_g / g
      m_rel_err : constant real_type := 0.5 * g_rel_err;
      res       : calibrated_result;
   begin
      res.nominal_value        := g_caliper;
      res.absolute_uncertainty := g_abs_err;
      res.relative_uncertainty := g_rel_err;
      res.derived_m_planck     := m_planck;
      res.m_planck_rel_err     := m_rel_err;
      res.caliper_bounded      := true;
      return res;
   end compute_with_uncertainty;

end gravitational_constant;
