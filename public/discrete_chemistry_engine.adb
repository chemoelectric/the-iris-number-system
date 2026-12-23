pragma ada_2022;

with ada.text_io;
with ada.numerics.generic_elementary_functions;

procedure discrete_chemistry_engine is
   type real is digits 12;
   package math is new
     ada.numerics.generic_elementary_functions (real);
   use math;

   -- physical constants in atomic units (a_0, e, m_e = 1)
   debye_conversion : constant real := 2.541746;

   type vector_3d is record
      x : real := 0.0;
      y : real := 0.0;
      z : real := 0.0;
   end record;

   function dot (a, b : in vector_3d) return real is
   begin
      return a.x * b.x + a.y * b.y + a.z * b.z;
   end dot;

   function norm (a : in vector_3d) return real is
   begin
      return sqrt (dot (a, a));
   end norm;

   -- compute molecular dipole moment of polar diatomic (e.g. hf)
   function compute_hf_dipole
     (r_equilibrium : in real;
      z_fluorine    : in real;
      z_hydrogen    : in real;
      valence_shift : in real) return real
     with pre => r_equilibrium > 0.0 and valence_shift >= 0.0
   is
      z_f_pos         : constant real := -0.52;
      z_h_pos         : constant real := z_f_pos + r_equilibrium;
      z_bond_centroid : constant real := z_f_pos + valence_shift;
      dipole_au       : real;
   begin
      dipole_au := z_hydrogen * z_h_pos +
                   (z_fluorine - 8.0) * z_f_pos -
                   2.0 * z_bond_centroid;
      return dipole_au * debye_conversion;
   end compute_hf_dipole;

   -- discrete partition function and entropy calculation
   type energy_array is array (positive range <>) of real;

   procedure compute_maxent_thermodynamics
     (energies    : in  energy_array;
      temperature : in  real;
      z_partition : out real;
      entropy     : out real)
     with pre => temperature > 0.0 and energies'length > 0
   is
      -- gas constant in kcal / (mol * k)
      beta  : constant real := 1.0 / (0.0019872 * temperature);
      prob  : energy_array (energies'range);
      sum_z : real := 0.0;
      s_val : real := 0.0;
   begin
      for i in energies'range loop
         prob (i) := exp (-beta * energies (i));
         sum_z := sum_z + prob (i);
      end loop;

      for i in energies'range loop
         prob (i) := prob (i) / sum_z;
         if prob (i) > 1.0e-15 then
            s_val := s_val - prob (i) * log (prob (i));
         end if;
      end loop;

      z_partition := sum_z;
      entropy     := s_val;
   end compute_maxent_thermodynamics;

   -- test execution
   hf_bond_length    : constant real := 1.733; -- a_0 (~0.917 angstrom)
   hf_shift          : constant real := 0.42;  -- a_0 from f nucleus
   calculated_dipole : real;

   vib_levels : constant energy_array (1 .. 4) :=
     (0.0, 11.85, 23.40, 34.65); -- kcal/mol for hf
   z_sum  : real;
   s_info : real;
begin
   calculated_dipole := compute_hf_dipole
     (r_equilibrium => hf_bond_length,
      z_fluorine    => 9.0,
      z_hydrogen    => 1.0,
      valence_shift => hf_shift);

   ada.text_io.put_line
     ("==================================================");
   ada.text_io.put_line
     ("Discrete Physical Chemistry Engine on Grid G_N");
   ada.text_io.put_line
     ("==================================================");
   ada.text_io.put_line
     ("Hydrogen Fluoride (HF) Bond Analysis:");
   ada.text_io.put_line
     ("  Equilibrium Bond Length: " &
      real'image (hf_bond_length) & " a_0");
   ada.text_io.put_line
     ("  Calculated Dipole Moment:" &
      real'image (calculated_dipole) & " Debye");

   compute_maxent_thermodynamics
     (energies    => vib_levels,
      temperature => 298.15,
      z_partition => z_sum,
      entropy     => s_info);

   ada.text_io.put_line
     ("Finite MaxEnt Vibrational Thermodynamics (298.15 K):");
   ada.text_io.put_line
     ("  Vibrational Partition Sum Z: " & real'image (z_sum));
   ada.text_io.put_line
     ("  Discrete Shannon Entropy S:  " & real'image (s_info));
   ada.text_io.put_line
     ("==================================================");
end discrete_chemistry_engine;
