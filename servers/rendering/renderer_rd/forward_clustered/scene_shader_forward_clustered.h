/**************************************************************************/
/*  scene_shader_forward_clustered.h                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include "servers/rendering/renderer_rd/pipeline_hash_map_rd.h"
#include "servers/rendering/renderer_rd/shaders/forward_clustered/scene_forward_clustered.glsl.gen.h"
#include "servers/rendering/renderer_rd/storage_rd/material_storage.h"
#include "servers/rendering/rendering_server_types.h"

namespace RendererSceneRenderImplementation {

class SceneShaderForwardClustered {
private:
	static SceneShaderForwardClustered *singleton;
	static Mutex singleton_mutex;

public:
	// Rendering features that need extra shader variants. Each distinct set of
	// features a variant needs is one ShaderRD group, compiled for every material
	// shader once all its features are enabled (enable_shader_features()). Group 0
	// needs none and is always compiled. Finer than "advanced": motion vectors
	// alone don't pull in the lightmap, separate specular, GI and bake variants.
	enum ShaderFeature {
		SHADER_FEATURE_SEPARATE_SPECULAR = 1 << 0,
		SHADER_FEATURE_LIGHTMAP = 1 << 1,
		SHADER_FEATURE_MOTION_VECTORS = 1 << 2,
		SHADER_FEATURE_DUAL_PARABOLOID = 1 << 3,
		SHADER_FEATURE_NORMAL_ROUGHNESS = 1 << 4,
		SHADER_FEATURE_VOXEL_GI = 1 << 5,
		SHADER_FEATURE_MATERIAL = 1 << 6,
		SHADER_FEATURE_SDF = 1 << 7,
		SHADER_FEATURE_MULTIVIEW = 1 << 8,
		SHADER_FEATURE_ALL_ADVANCED = SHADER_FEATURE_SEPARATE_SPECULAR | SHADER_FEATURE_LIGHTMAP | SHADER_FEATURE_MOTION_VECTORS | SHADER_FEATURE_DUAL_PARABOLOID | SHADER_FEATURE_NORMAL_ROUGHNESS | SHADER_FEATURE_VOXEL_GI | SHADER_FEATURE_MATERIAL | SHADER_FEATURE_SDF,
	};

	// Not an enum because these values are constants that are processed as numbers
	// to arrive at a unique version for a particular shader.
	struct ShaderVersion {
		constexpr static uint16_t SHADER_VERSION_DEPTH_PASS = 0;
		constexpr static uint16_t SHADER_VERSION_DEPTH_PASS_DP = 1;
		constexpr static uint16_t SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS = 2;
		constexpr static uint16_t SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI = 3;
		constexpr static uint16_t SHADER_VERSION_DEPTH_PASS_MULTIVIEW = 4;
		constexpr static uint16_t SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW = 5;
		constexpr static uint16_t SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW = 6;
		constexpr static uint16_t SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL = 7;
		constexpr static uint16_t SHADER_VERSION_DEPTH_PASS_WITH_SDF = 8;
		constexpr static uint16_t SHADER_VERSION_COLOR_PASS = 9;
	};

	enum ShaderColorPassFlags {
		SHADER_COLOR_PASS_FLAG_UBERSHADER = 1 << 0,
		SHADER_COLOR_PASS_FLAG_SEPARATE_SPECULAR = 1 << 1,
		SHADER_COLOR_PASS_FLAG_LIGHTMAP = 1 << 2,
		SHADER_COLOR_PASS_FLAG_MULTIVIEW = 1 << 3,
		SHADER_COLOR_PASS_FLAG_MOTION_VECTORS = 1 << 4,
		SHADER_COLOR_PASS_FLAG_COUNT = 1 << 5
	};

	enum PipelineVersion {
		PIPELINE_VERSION_DEPTH_PASS,
		PIPELINE_VERSION_DEPTH_PASS_DP,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI,
		PIPELINE_VERSION_DEPTH_PASS_WITH_MATERIAL,
		PIPELINE_VERSION_DEPTH_PASS_WITH_SDF,
		PIPELINE_VERSION_DEPTH_PASS_MULTIVIEW,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW,
		PIPELINE_VERSION_COLOR_PASS,
		PIPELINE_VERSION_MAX
	};

	enum PipelineColorPassFlags {
		PIPELINE_COLOR_PASS_FLAG_TRANSPARENT = 1 << 0, // Can't combine with SEPARATE_SPECULAR.
		PIPELINE_COLOR_PASS_FLAG_SEPARATE_SPECULAR = 1 << 1, // Can't combine with TRANSPARENT.
		PIPELINE_COLOR_PASS_FLAG_LIGHTMAP = 1 << 2,
		PIPELINE_COLOR_PASS_FLAG_MULTIVIEW = 1 << 3,
		PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS = 1 << 4,
		PIPELINE_COLOR_PASS_FLAG_OPTIONS = 5,
		PIPELINE_COLOR_PASS_FLAG_COMBINATIONS = 1 << PIPELINE_COLOR_PASS_FLAG_OPTIONS,
	};

	struct ShaderSpecialization {
		union {
			uint32_t packed_0;

			struct {
				uint32_t use_forward_gi : 1;
				uint32_t use_light_projector : 1;
				uint32_t use_light_soft_shadows : 1;
				uint32_t use_directional_soft_shadows : 1;
				uint32_t decal_use_mipmaps : 1;
				uint32_t projector_use_mipmaps : 1;
				uint32_t use_depth_fog : 1;
				uint32_t use_lightmap_bicubic_filter : 1;
				uint32_t soft_shadow_samples : 6;
				uint32_t penumbra_shadow_samples : 6;
				uint32_t directional_soft_shadow_samples : 6;
				uint32_t directional_penumbra_shadow_samples : 6;
			};
		};

		union {
			uint32_t packed_1;

			struct {
				uint32_t multimesh : 1;
				uint32_t multimesh_format_2d : 1;
				uint32_t multimesh_has_color : 1;
				uint32_t multimesh_has_custom_data : 1;
				uint32_t fog_use_legacy_blending : 1;
				uint32_t cluster_has_area_light : 1;
				uint32_t use_lightmap_specular : 1;
				uint32_t material_feedback : 1;
				// Reflection probe capture sampling the DDGI probes (bindings 42-45);
				// compiled out of every other pipeline.
				uint32_t ddgi_probe_capture : 1;
				uint32_t multimesh_gpu_culling : 1;
				uint32_t gpu_instances : 1; // Instance data from the GPU path (binding 47).
				// A light in the frame has a size: compile the sized-light shading in
				// (sphere irradiance, LTC sphere specular). Without it the light loop
				// is the point-light code only (docs/rendering/PERFORMANCE.md).
				uint32_t use_light_size : 1;
			};
		};

		uint32_t packed_2;
	};

	struct UbershaderConstants {
		union {
			uint32_t packed_0;

			struct {
				uint32_t cull_mode : 2;
			};
		};
	};

	struct MaterialData;

	// D036: the parameters (the std140 MaterialUniforms block) of all materials
	// of one shader, one slot each, in pages of storage buffers that never
	// move. Materials of one page with the same textures share a uniform set
	// (a group); its id replaces the material id in the render sort key, so
	// they draw together and the instance data says which slot to read.
	// Shared by the shader and its materials: the shader can go first.
	struct MaterialTable {
		static constexpr uint32_t FIRST_PAGE_SLOTS = 16;
		static constexpr uint32_t MAX_PAGE_SLOTS = 4096;

		struct Page {
			RID buffer;
			uint32_t capacity = 0;
			uint32_t used = 0; // Slots handed out at least once.
			LocalVector<uint32_t> free_slots;
		};
		struct GroupKey {
			uint32_t page = 0;
			Vector<RID> textures;
			// Texture streaming feedback is per material: such materials keep a group of their own.
			RID material_feedback;
			bool operator==(const GroupKey &p_other) const { return page == p_other.page && material_feedback == p_other.material_feedback && textures == p_other.textures; }
			uint32_t hash() const;
		};
		struct Group {
			uint32_t id = 0;
			GroupKey key;
			RID uniform_set;
			LocalVector<MaterialData *> members;
		};

		uint32_t refcount = 1;
		uint32_t stride = 0; // ShaderData::ubo_size.
		LocalVector<Page> pages;
		HashMap<GroupKey, Group *> groups;

		void allocate_slot(uint32_t &r_page, uint32_t &r_slot);
		void free_slot(uint32_t p_page, uint32_t p_slot);
		static void unref(MaterialTable *p_table);
		static void _group_uniform_set_erased(void *p_group);
	};

	struct ShaderData : public RendererRD::MaterialStorage::ShaderData {
		enum DepthDraw {
			DEPTH_DRAW_DISABLED,
			DEPTH_DRAW_OPAQUE,
			DEPTH_DRAW_ALWAYS
		};

		enum DepthTest {
			DEPTH_TEST_DISABLED,
			DEPTH_TEST_ENABLED,
			DEPTH_TEST_ENABLED_INVERTED,
		};

		enum CullVariant {
			CULL_VARIANT_NORMAL,
			CULL_VARIANT_REVERSED,
			CULL_VARIANT_DOUBLE_SIDED,
			CULL_VARIANT_MAX

		};

		enum AlphaAntiAliasing {
			ALPHA_ANTIALIASING_OFF,
			ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE,
			ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE
		};

		enum StencilFlags {
			STENCIL_FLAG_READ = 1,
			STENCIL_FLAG_WRITE = 2,
			STENCIL_FLAG_WRITE_DEPTH_FAIL = 4,
		};

		enum StencilCompare {
			STENCIL_COMPARE_LESS,
			STENCIL_COMPARE_EQUAL,
			STENCIL_COMPARE_LESS_OR_EQUAL,
			STENCIL_COMPARE_GREATER,
			STENCIL_COMPARE_NOT_EQUAL,
			STENCIL_COMPARE_GREATER_OR_EQUAL,
			STENCIL_COMPARE_ALWAYS,
			STENCIL_COMPARE_MAX // Not an actual operator, just the amount of operators.
		};

		struct PipelineKey {
			RD::VertexFormatID vertex_format_id;
			RD::FramebufferFormatID framebuffer_format_id;
			RD::PolygonCullMode cull_mode = RD::POLYGON_CULL_MAX;
			RSE::PrimitiveType primitive_type = RSE::PRIMITIVE_MAX;
			PipelineVersion version = PipelineVersion::PIPELINE_VERSION_MAX;
			uint32_t color_pass_flags = 0;
			ShaderSpecialization shader_specialization = {};
			uint32_t wireframe = false;
			uint32_t ubershader = false;

			uint32_t hash() const {
				uint32_t h = hash_murmur3_one_64(vertex_format_id);
				h = hash_murmur3_one_32(framebuffer_format_id, h);
				h = hash_murmur3_one_32(cull_mode, h);
				h = hash_murmur3_one_32(primitive_type, h);
				h = hash_murmur3_one_32(version, h);
				h = hash_murmur3_one_32(color_pass_flags, h);
				h = hash_murmur3_one_32(shader_specialization.packed_0, h);
				h = hash_murmur3_one_32(shader_specialization.packed_1, h);
				h = hash_murmur3_one_32(shader_specialization.packed_2, h);
				h = hash_murmur3_one_32(wireframe, h);
				h = hash_murmur3_one_32(ubershader, h);
				return hash_fmix32(h);
			}

			bool operator==(const PipelineKey &p_other) const {
				return vertex_format_id == p_other.vertex_format_id && framebuffer_format_id == p_other.framebuffer_format_id && cull_mode == p_other.cull_mode && primitive_type == p_other.primitive_type && version == p_other.version && color_pass_flags == p_other.color_pass_flags && shader_specialization.packed_0 == p_other.shader_specialization.packed_0 && shader_specialization.packed_1 == p_other.shader_specialization.packed_1 && shader_specialization.packed_2 == p_other.shader_specialization.packed_2 && wireframe == p_other.wireframe && ubershader == p_other.ubershader;
			}
		};

		void _create_pipeline(PipelineKey p_pipeline_key);
		PipelineHashMapRD<PipelineKey, ShaderData, void (ShaderData::*)(PipelineKey)> pipeline_hash_map;

		RID version;

		static const uint32_t VERTEX_INPUT_MASKS_SIZE = ShaderVersion::SHADER_VERSION_COLOR_PASS * 2 + SHADER_COLOR_PASS_FLAG_COUNT;
		std::atomic<uint64_t> vertex_input_masks[VERTEX_INPUT_MASKS_SIZE] = {};

		Vector<ShaderCompiler::GeneratedCode::Texture> texture_uniforms;

		Vector<uint32_t> ubo_offsets;
		uint32_t ubo_size = 0;
		MaterialTable *material_table = nullptr; // Slots of ubo_size bytes.

		String code;

		DepthDraw depth_draw = DEPTH_DRAW_OPAQUE;
		DepthTest depth_test = DEPTH_TEST_ENABLED;
		bool writes_fragment_depth = false;

		int blend_mode = BLEND_MODE_MIX;
		int depth_test_disabledi = 0;
		int depth_test_invertedi = 0;
		int alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;

		bool uses_point_size = false;
		bool uses_alpha = false;
		bool uses_blend_alpha = false;
		bool uses_alpha_clip = false;
		bool uses_alpha_antialiasing = false;
		bool uses_depth_prepass_alpha = false;
		bool uses_discard = false;
		bool uses_roughness = false;
		bool uses_normal = false;
		bool uses_tangent = false;
		bool writes_tangent = false;
		bool uses_particle_trails = false;
		bool uses_normal_map = false;
		bool uses_bent_normal_map = false;
		bool wireframe = false;

		bool unshaded = false;
		bool uses_vertex = false;
		bool uses_position = false;
		bool uses_sss = false;
		bool uses_transmittance = false;
		bool uses_screen_texture = false;
		bool uses_depth_texture = false;
		bool uses_normal_texture = false;
		bool uses_time = false;
		bool uses_vertex_time = false;
		bool uses_fragment_time = false;
		bool writes_modelview_or_projection = false;
		bool uses_custom_vertex_transform = false;
		bool uses_world_coordinates = false;
		bool uses_screen_texture_mipmaps = false;
		bool uses_z_clip_scale = false;
		RSE::CullMode cull_mode = RSE::CULL_MODE_DISABLED;

		bool stencil_enabled = false;
		uint32_t stencil_flags = 0;
		StencilCompare stencil_compare = STENCIL_COMPARE_LESS;
		uint32_t stencil_reference = 0;

		uint64_t last_pass = 0;
		uint32_t index = 0;

		// RT Classification. Lazily allocated only when the shader has `#if defined(RT)` divergence.
		struct RTClassification {
			String code;
			DepthDraw depth_draw = DEPTH_DRAW_OPAQUE;
			DepthTest depth_test = DEPTH_TEST_ENABLED;
			int blend_mode = BLEND_MODE_MIX;
			int alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;
			RSE::CullMode cull_mode = RSE::CULL_MODE_BACK;
			bool uses_alpha = false;
			bool uses_blend_alpha = false;
			bool uses_alpha_clip = false;
			bool uses_alpha_antialiasing = false;
			bool uses_depth_prepass_alpha = false;
			bool uses_screen_texture = false;
			bool uses_depth_texture = false;
			bool uses_normal_texture = false;
		};
		RTClassification *rt = nullptr;

		_FORCE_INLINE_ bool uses_alpha_pass() const {
			bool has_read_screen_alpha = uses_screen_texture || uses_depth_texture || uses_normal_texture;
			bool has_base_alpha = (uses_alpha && (!uses_alpha_clip || uses_alpha_antialiasing)) || has_read_screen_alpha;
			bool has_blend_alpha = uses_blend_alpha;
			bool has_alpha = has_base_alpha || has_blend_alpha;
			bool no_depth_draw = depth_draw == DEPTH_DRAW_DISABLED;
			bool no_depth_test = depth_test != DEPTH_TEST_ENABLED;
			return has_alpha || has_read_screen_alpha || no_depth_draw || no_depth_test;
		}

		_FORCE_INLINE_ bool uses_depth_in_alpha_pass() const {
			bool no_depth_draw = depth_draw == DEPTH_DRAW_DISABLED;
			bool no_depth_test = depth_test != DEPTH_TEST_ENABLED;
			return (uses_depth_prepass_alpha || uses_alpha_antialiasing) && !(no_depth_draw || no_depth_test);
		}

		// RT-side alpha-pass helpers; fall back to raster when no divergence.
		_FORCE_INLINE_ bool rt_uses_alpha_pass() const {
			if (!rt) {
				return uses_alpha_pass();
			}
			bool has_read_screen_alpha = rt->uses_screen_texture || rt->uses_depth_texture || rt->uses_normal_texture;
			bool has_base_alpha = (rt->uses_alpha && (!rt->uses_alpha_clip || rt->uses_alpha_antialiasing)) || has_read_screen_alpha;
			bool has_blend_alpha = rt->uses_blend_alpha;
			bool has_alpha = has_base_alpha || has_blend_alpha;
			bool no_depth_draw = rt->depth_draw == DEPTH_DRAW_DISABLED;
			bool no_depth_test = rt->depth_test != DEPTH_TEST_ENABLED;
			return has_alpha || has_read_screen_alpha || no_depth_draw || no_depth_test;
		}

		// The path tracer traces alpha blending and refraction of BaseMaterial3D
		// (StandardMaterial3D, ORMMaterial3D) itself, so those surfaces go into
		// the TLAS instead of the raster transparent pass. Anything else that
		// needs the alpha pass (custom shaders, add/sub/mul blending, billboards,
		// proximity fade, stencil, no depth test) stays raster.
		bool rt_traces_transparency() const {
			if (rt || !uses_alpha || uses_alpha_clip || uses_blend_alpha || unshaded || stencil_enabled) {
				return false;
			}
			if (depth_test != DEPTH_TEST_ENABLED || uses_normal_texture || writes_modelview_or_projection || uses_particle_trails) {
				return false;
			}
			// BaseMaterial3D always declares "albedo" and starts with this note.
			if (!uniforms.has("albedo") || !code.begins_with("// NOTE: Shader automatically converted from")) {
				return false;
			}
			// Refraction reads the depth texture too; proximity fade needs it for real.
			return !uses_depth_texture || (uniforms.has("refraction") && !uniforms.has("proximity_fade_distance"));
		}

		_FORCE_INLINE_ bool rt_uses_depth_in_alpha_pass() const {
			if (!rt) {
				return uses_depth_in_alpha_pass();
			}
			bool no_depth_draw = rt->depth_draw == DEPTH_DRAW_DISABLED;
			bool no_depth_test = rt->depth_test != DEPTH_TEST_ENABLED;
			return (rt->uses_depth_prepass_alpha || rt->uses_alpha_antialiasing) && !(no_depth_draw || no_depth_test);
		}

		_FORCE_INLINE_ RSE::CullMode rt_cull_mode() const {
			return rt ? rt->cull_mode : cull_mode;
		}

		_FORCE_INLINE_ bool uses_shared_shadow_material() const {
			bool backface_culling = cull_mode == RSE::CULL_MODE_BACK;
			return !uses_particle_trails && !writes_modelview_or_projection && !uses_vertex && !uses_position && !uses_discard && !uses_depth_prepass_alpha && !uses_alpha_clip && !uses_alpha_antialiasing && backface_culling && !uses_point_size && !uses_world_coordinates && !wireframe && !uses_z_clip_scale && !stencil_enabled;
		}

		virtual void set_code(const String &p_Code) override;
		virtual void set_code_rt(const String &p_code_rt) override;

		virtual bool is_animated() const override;
		virtual bool casts_shadows() const override;
		virtual RenderingServerTypes::ShaderNativeSourceCode get_native_source_code() const override;
		virtual Pair<ShaderRD *, RID> get_native_shader_and_version() const override;
		uint16_t _get_shader_version(PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader) const;
		RID _get_shader_variant(uint16_t p_shader_version) const;
		void _clear_vertex_input_mask_cache();
		RID get_shader_variant(PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader) const;
		uint64_t get_vertex_input_mask(PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader);
		RD::PolygonCullMode get_cull_mode_from_cull_variant(CullVariant p_cull_variant);
		bool is_valid() const;

		SelfList<ShaderData> shader_list_element;
		ShaderData();
		virtual ~ShaderData();
	};

	SelfList<ShaderData>::List shader_list;

	RendererRD::MaterialStorage::ShaderData *_create_shader_func();
	static RendererRD::MaterialStorage::ShaderData *_create_shader_funcs() {
		return static_cast<SceneShaderForwardClustered *>(singleton)->_create_shader_func();
	}

	struct MaterialData : public RendererRD::MaterialStorage::MaterialData {
		ShaderData *shader_data = nullptr;
		RID uniform_set; // The group's.
		// Material table (D036): this material's parameter slot and group.
		MaterialTable *table = nullptr;
		uint32_t table_page = UINT32_MAX;
		uint32_t table_slot = 0; // In the page; what the instance data carries.
		MaterialTable::Group *group = nullptr;
		uint32_t group_member = 0; // Index in group->members.
		Vector<uint8_t> table_ubo;
		Vector<RID> table_textures;
		// Sort key id: materials with the same id draw alike (0: no uniform set).
		uint32_t get_group_id() const { return group ? group->id : 0; }
		void _table_leave_group();
		void _table_release();
		uint64_t last_pass = 0;
		uint32_t index = 0;
		RID next_pass;
		uint8_t priority;
		virtual void set_render_priority(int p_priority);
		virtual void set_next_pass(RID p_pass);
		virtual bool update_parameters(const HashMap<StringName, Variant> &p_parameters, bool p_uniform_dirty, bool p_textures_dirty);
		virtual ~MaterialData();
	};

	RendererRD::MaterialStorage::MaterialData *_create_material_func(ShaderData *p_shader);
	static RendererRD::MaterialStorage::MaterialData *_create_material_funcs(RendererRD::MaterialStorage::ShaderData *p_shader) {
		return static_cast<SceneShaderForwardClustered *>(singleton)->_create_material_func(static_cast<ShaderData *>(p_shader));
	}

	SceneForwardClusteredShaderRD shader;
	ShaderCompiler compiler;
	uint32_t material_group_last_id = 0;
	bool emulate_point_size = false;
	bool depth_prepass_enabled = false;

	RID default_shader;
	RID default_material;
	RID overdraw_material_shader;
	RID overdraw_material;
	RID debug_shadow_splits_material_shader;
	RID debug_shadow_splits_material;
	RID debug_cluster_lod_material_shader;
	RID debug_cluster_lod_material;
	RID default_shader_rd;
	RID default_multiview_shader_rd; // This is lazily initialized, use "get_default_shader_rd" instead.
	RID default_shader_sdfgi_rd;

	RID default_vec4_xform_buffer;
	RID default_vec4_xform_uniform_set;
	RID default_material_feedback_buffer;

	RID shadow_sampler;

	RID default_material_uniform_set;
	ShaderData *default_material_shader_ptr = nullptr;

	RID overdraw_material_uniform_set;
	ShaderData *overdraw_material_shader_ptr = nullptr;

	RID debug_shadow_splits_material_uniform_set;
	ShaderData *debug_shadow_splits_material_shader_ptr = nullptr;

	RID debug_cluster_lod_material_uniform_set;
	ShaderData *debug_cluster_lod_material_shader_ptr = nullptr;

	ShaderSpecialization default_specialization = {};

	uint32_t pipeline_compilations[RSE::PIPELINE_SOURCE_MAX] = {};

	// Pipeline creation time by kind, printed on exit with --verbose: [0] specialized, [1] ubershader.
	SafeNumeric<uint32_t> pipelines_created[2];
	SafeNumeric<uint64_t> pipeline_create_usec[2];

	bool initializing_default_shader = false; // The default shader keeps its depth variants: shared shadows draw with it.
	LocalVector<uint32_t> group_features; // ShaderFeature bits each group needs, by group id.
	std::atomic<uint32_t> enabled_features = 0;
	Mutex group_enable_mutex;
	uint32_t _get_variant_group(uint32_t p_features);
	void _ensure_variant_group_enabled(uint16_t p_shader_version);

	SceneShaderForwardClustered();
	~SceneShaderForwardClustered();

	void init(const String p_defines);
	void set_default_specialization(const ShaderSpecialization &p_specialization);
	void enable_shader_features(uint32_t p_features);
	void enable_multiview_shader_group();
	void enable_advanced_shader_group(bool p_needs_multiview = false); // Every feature: shader baking.
	bool is_multiview_shader_group_enabled() const;
	bool is_advanced_shader_group_enabled(bool p_multiview) const;
	uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);
	RID get_default_shader_rd(bool p_is_multiview = false);
};

} // namespace RendererSceneRenderImplementation
