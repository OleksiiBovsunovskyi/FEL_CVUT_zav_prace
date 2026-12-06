using System;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.Primitives;
using Avalonia.Input;
using Avalonia.Interactivity;

namespace AppView.CustomControlls.NumericVariableField;
public class NumericVariableField : NumericUpDown
{
    protected override Type StyleKeyOverride => typeof(NumericUpDown);

    public static readonly StyledProperty<double> PixelsPerStepProperty =
        AvaloniaProperty.Register<NumericVariableField, double>(
            nameof(PixelsPerStep), 4);

    public double PixelsPerStep
    {
        get => GetValue(PixelsPerStepProperty);
        set => SetValue(PixelsPerStepProperty, value);
    }

    private const double DragThreshold = 3;

    private TextBox? _textBox;
    private Point _start;
    private decimal _startValue;
    private bool _pressed;
    private bool _dragging;

    public NumericVariableField()
    {
        ShowButtonSpinner = false;

        AddHandler(PointerPressedEvent, OnPressed, RoutingStrategies.Tunnel);
        AddHandler(PointerMovedEvent, OnMoved, RoutingStrategies.Tunnel);
        AddHandler(PointerReleasedEvent, OnReleased, RoutingStrategies.Tunnel);
    }

    protected override void OnApplyTemplate(TemplateAppliedEventArgs e)
    {
        base.OnApplyTemplate(e);
        _textBox = e.NameScope.Find<TextBox>("PART_TextBox");
    }

    private void OnPressed(object? sender, PointerPressedEventArgs e)
    {
        if (_textBox?.IsFocused == true)
            return;
            
        if (!e.GetCurrentPoint(this).Properties.IsLeftButtonPressed)
            return;

        _pressed = true;
        _dragging = false;
        _start = e.GetPosition(this);
        _startValue = Value ?? 0;
        e.Pointer.Capture(this);
        e.Handled = true;
    }

    private void OnMoved(object? sender, PointerEventArgs e)
    {
        if (!_pressed)
            return;

        double dx = e.GetPosition(this).X - _start.X;
        if (!_dragging && Math.Abs(dx) < DragThreshold)
            return;

        _dragging = true;
        var steps = (decimal)Math.Round(dx / PixelsPerStep);
        Value = Math.Clamp(_startValue + steps * Increment, Minimum, Maximum);
        e.Handled = true;
    }

    private void OnReleased(object? sender, PointerReleasedEventArgs e)
    {
        if (!_pressed)
            return;
        // Free the pointer after drag ended
        bool wasDragging = _dragging;
        _pressed = false;
        _dragging = false;
        e.Pointer.Capture(null);
        e.Handled = true;

        // Normal click, edit text
        if (!wasDragging && _textBox != null)
        {
            _textBox.Focus();
            _textBox.SelectAll();
        }
    }
}