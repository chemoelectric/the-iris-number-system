pragma ada_2022;

-- wave_propagation_speed.ads
--
-- exact speed of electromagnetic influences in undisturbed space.
-- in the si system, this value is an exact integer constant.
--
-- generic formal parameter:
--   real_type: any floating-point or arbitrary-precision real type
--              (such as standard.long_float or big_real).

generic
   type real_type is digits <>;
package wave_propagation_speed is

   -- returns the exact value of c: 299_792_458.0 m/s
   function value return real_type
   with
      post => value'result > 0.0;

end wave_propagation_speed;
